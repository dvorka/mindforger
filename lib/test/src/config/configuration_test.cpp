/*
 configuration_test.cpp     MindForger configuration test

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

#include "../../../src/representations/markdown/markdown_configuration_representation.h"
#include "../../../src/config/repository_configuration.h"

#include <gtest/gtest.h>
#include "../test_utils.h"

extern char* getMindforgerGitHomePath();

using namespace std;

TEST(ConfigurationTestCase, FromConstructor)
{
    string repositoryPath{"/lib/test/resources/basic-repository"};
    repositoryPath.insert(0, getMindforgerGitHomePath());

    m8r::MarkdownRepositoryConfigurationRepresentation repositoryConfigRepresentation{};
    m8r::Configuration& config = m8r::Configuration::getInstance();
    config.clear();
    config.setConfigFilePath("/tmp/cfg-ctc-fc.md");
    config.setActiveRepository(
        config.addRepository(m8r::RepositoryIndexer::getRepositoryForPath(repositoryPath)),
        repositoryConfigRepresentation
    );

    cout << endl << "Active repository:" << endl << "  " << config.getActiveRepository()->getDir();
    cout << endl << "Repositories[" << config.getRepositories().size() << "]:";
    for(auto& r:config.getRepositories()) {
        cout << endl << "  " << r.first;
    }
    cout << endl;

    EXPECT_GE(config.getRepositories().size(), 1);
}

TEST(ConfigurationTestCase, FromEnvironment)
{
    // set MINDFORGER_REPOSITORY environment variable
    const char* envVarName = "MINDFORGER_REPOSITORY";
    const char* relativeRepositoryPath = "/lib/test/resources/basic-repository";
    char* envVar = new char[strlen(envVarName)+1+strlen(getMindforgerGitHomePath())+strlen(relativeRepositoryPath)+1];
    envVar[0] = 0;
    strcat(envVar, envVarName);
    strcat(envVar, "=");
    strcat(envVar, getMindforgerGitHomePath());
    strcat(envVar, relativeRepositoryPath);
    putenv(envVar);
    cout << "Setting env:" << endl << "  " << envVar << endl;

    m8r::MarkdownRepositoryConfigurationRepresentation repositoryConfigRepresentation{};
    m8r::Configuration& config = m8r::Configuration::getInstance();
    config.clear();
    config.setConfigFilePath("/tmp/cfg-ctc-fe.md");

    config.setActiveRepository(
        config.addRepository(
            m8r::RepositoryIndexer::getRepositoryForPath(config.getRepositoryPathFromEnv())),
        repositoryConfigRepresentation
    );

    if(config.getActiveRepository()) {
        cout << endl << "Active repository:" << endl << "  " << config.getActiveRepository()->getDir();
        cout << endl << "Repositories[" << config.getRepositories().size() << "]:";
        for(auto& r:config.getRepositories()) {
            cout << endl << "  " << r.first;
        }
        EXPECT_GE(config.getRepositories().size(), 1);
    } else {
        FAIL() << "Repository environment variable is NOT set!" << endl;
    }
    cout << endl;

    // unset environment variable
#ifdef _WIN32
    envVar[0] = 0;
    strcat(envVar, m8r::ENV_VAR_M8R_REPOSITORY);
    strcat(envVar, "=");
   _putenv(envVar);
#else
    unsetenv(m8r::ENV_VAR_M8R_REPOSITORY);
#endif //_WIN32
    delete[] envVar;
}

TEST(ConfigurationTestCase, SaveDefaultConfig)
{
    // GIVEN
    m8r::filesystem::File file{"/tmp/.mindforger.md.default"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    // default theme is platform specific (Windows: native, other platforms: dark)
    string expectedTheme{"Theme: "};
    expectedTheme += m8r::UI_DEFAULT_THEME;

    // WHEN
    configRepresentation.save(file);

    // THEN
    string* asString = m8r::fileToString(file.getName());
    EXPECT_NE(std::string::npos, asString->find(expectedTheme));
    EXPECT_NE(std::string::npos, asString->find("Time scope: 0y0m0d0h0m"));
    EXPECT_NE(std::string::npos, asString->find("Editor syntax highlighting: yes"));
    EXPECT_NE(std::string::npos, asString->find("Save reads metadata: yes"));
    EXPECT_NE(std::string::npos, asString->find("Active repository: ~/mindforger-repository"));
    EXPECT_NE(std::string::npos, asString->find("Repository: ~/mindforger-repository"));
    EXPECT_NE(std::string::npos, asString->find("Mind state: think"));
    EXPECT_NE(std::string::npos, asString->find("Autolinking: yes"));
    EXPECT_NE(std::string::npos, asString->find("Enable math support in Markdown: katex"));
    delete asString;
}

TEST(ConfigurationTestCase, FreshConfigThinksAutolinksAndMath)
{
    // GIVEN: snapshot of the current configuration to be restored after the test
    string snapshotConfigPath{"/tmp/cfg-ctc-fresh-snapshot.md"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();
    string backupConfigPath = c.getConfigFilePath();
    c.setConfigFilePath(snapshotConfigPath);
    configRepresentation.save(c);
    c.setDesiredMindState(m8r::Configuration::MindState::SLEEPING);
    c.setAutolinking(false);
    c.setUiEnableMathInMd(m8r::Configuration::MathJsLibSupport::MATH_NO);

    // WHEN: configuration is reset to defaults (fresh installation)
    c.clear();

    // THEN
    EXPECT_EQ(m8r::Configuration::MindState::THINKING, c.getDesiredMindState());
    EXPECT_EQ(m8r::Configuration::MindState::SLEEPING, c.getMindState());
    EXPECT_TRUE(c.isAutolinking());
    EXPECT_EQ(m8r::Configuration::MathJsLibSupport::MATH_KATEX, c.getUiEnableMathInMd());

    // cleanup
    c.setConfigFilePath(snapshotConfigPath);
    ASSERT_TRUE(configRepresentation.load(c));
    c.setConfigFilePath(backupConfigPath);
}

TEST(ConfigurationTestCase, SaveAndLoad)
{
    // GIVEN
    m8r::TestSandbox box{"", true};
    string mdFilename{"custom-repository-single-file.md"};
    string mdFilePath{box.addMdFile(mdFilename)};
    cout <<
    "Test directories:" << endl <<
    "  home   :" << box.testHomePath << endl <<
    "  MF cfg :" << box.configPath << endl <<
    "  MD file:" << mdFilePath << endl
    ;
    string expectedRepositoryConfigurationPath{box.repositoryPath};
    expectedRepositoryConfigurationPath += FILE_PATH_SEPARATOR;
    expectedRepositoryConfigurationPath += m8r::FILENAME_M8R_REPOSITORY_CONFIGURATION;

    string timeScopeAsString{};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::MarkdownRepositoryConfigurationRepresentation repositoryConfigRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();

    string backupFile = c.getConfigFilePath();
    string backupTheme = c.getUiThemeName();
    string backupLocale = c.getUiLocale();
    m8r::TimeScope backupTimeScope = c.getTimeScope();
    bool backupReadsMetadata = c.isSaveReadsMetadata();
    bool backupNotebookButton = c.isUiEditorEnableSyntaxHighlighting();
    m8r::Repository* backupActiveRepository;
    if(c.isActiveRepository()) {
        backupActiveRepository = new m8r::Repository(*c.getActiveRepository());
    } else {
        backupActiveRepository = nullptr;
    }

    /*
     * SAVE: mode ~ single MD file edit
     */

    c.setConfigFilePath(box.configPath);
    c.setUiThemeName("CRAZYCOLORS");
    c.setUiLocale(m8r::UI_LOCALE_ZH_CN);
    m8r::TimeScope ts{1,2,33,4,55};
    c.setTimeScope(ts);
    c.setSaveReadsMetadata(false);
    c.setUiEditorEnableSyntaxHighlighting(false);
    m8r::Repository* r = new m8r::Repository{
        box.repositoryPath,
        m8r::Repository::RepositoryType::MINDFORGER,
        m8r::Repository::RepositoryMode::REPOSITORY,
        mdFilename
    };
    c.setActiveRepository(c.addRepository(r), repositoryConfigRepresentation);

    // ADD custom organizer (will be deleted by repository configuration destructor)
    string oName{"Custom repository configuration test organizer"};
    m8r::EisenhowerMatrix* o = new m8r::EisenhowerMatrix{oName};
    c.getRepositoryConfiguration().addOrganizer(o);

    configRepresentation.save(c);

    // asserts
    std::unique_ptr<string> asString{m8r::fileToString(c.getConfigFilePath())};
    EXPECT_NE(std::string::npos, asString.get()->find("Theme: CRAZYCOLORS"));
    EXPECT_NE(std::string::npos, asString.get()->find("Locale: zh_CN"));
    EXPECT_NE(std::string::npos, asString.get()->find("Time scope: 1y2m33d4h55m"));
    EXPECT_NE(std::string::npos, asString.get()->find("Editor syntax highlighting: no"));
    EXPECT_NE(std::string::npos, asString.get()->find("Save reads metadata: no"));
    EXPECT_NE(std::string::npos, asString.get()->find(string("Active repository: ") + box.repositoryPath));
    EXPECT_NE(std::string::npos, asString.get()->find(string("Repository: ") + box.repositoryPath));
    // r deleted by configuration destructor
    EXPECT_TRUE(c.hasRepositoryConfiguration());
    EXPECT_EQ(expectedRepositoryConfigurationPath, c.getRepositoryConfigFilePath());
    EXPECT_EQ(2, c.getRepositoryConfiguration().getOrganizers().size());

    /*
     * LOAD
     */

    c.setConfigFilePath(box.configPath);
    cout << "Test: loading configuration from:" << endl <<
            "  '" << c.getConfigFilePath() << "' (config)" << endl <<
            "  '" << box.configPath << "' (expected)" << endl
    ;

    bool loaded = configRepresentation.load(c);

    // asserts
    ASSERT_TRUE(loaded);
    EXPECT_EQ("CRAZYCOLORS", c.getUiThemeName());
    EXPECT_EQ("zh_CN", c.getUiLocale());
    c.getTimeScope().toString(timeScopeAsString);
    EXPECT_EQ("1y2m33d4h55m", timeScopeAsString);
    EXPECT_FALSE(c.isSaveReadsMetadata());
    EXPECT_FALSE(c.isUiEditorEnableSyntaxHighlighting());

    EXPECT_GE(c.getRepositories().size(), 1);
    EXPECT_NE(c.getRepositories().end(), c.getRepositories().find(box.repositoryPath));
    c.getRepositories().find(box.repositoryPath)->second->print();
    EXPECT_EQ(box.repositoryPath, c.getRepositories().find(box.repositoryPath)->second->getPath());
    EXPECT_EQ(box.repositoryPath, c.getRepositories().find(box.repositoryPath)->second->getDir());
    EXPECT_EQ("", c.getRepositories().find(box.repositoryPath)->second->getFile());
    EXPECT_EQ(m8r::Repository::RepositoryMode::REPOSITORY, c.getRepositories().find(box.repositoryPath)->second->getMode());

    EXPECT_NE(nullptr, c.getActiveRepository());
    c.getActiveRepository()->print();
    EXPECT_EQ(box.repositoryPath, c.getActiveRepository()->getPath());
    EXPECT_EQ(box.repositoryPath, c.getActiveRepository()->getDir());
    EXPECT_EQ("", c.getActiveRepository()->getFile());
    EXPECT_EQ(m8r::Repository::RepositoryMode::REPOSITORY, c.getActiveRepository()->getMode());
    // r deleted by configuration destructor

    // configuration cleanup
    c.setConfigFilePath(backupFile);
    c.setUiThemeName(backupTheme);
    c.setUiLocale(backupLocale);
    c.setTimeScope(backupTimeScope);
    c.setSaveReadsMetadata(backupReadsMetadata);
    c.setUiEditorEnableSyntaxHighlighting(backupNotebookButton);
    if(backupActiveRepository) {
        c.setActiveRepository(c.addRepository(backupActiveRepository), repositoryConfigRepresentation);
    } else {
        c.setActiveRepository(nullptr, repositoryConfigRepresentation);
    }
}

TEST(ConfigurationTestCase, MathSupportSaveAndLoad)
{
    // GIVEN
    string configPath{"/tmp/cfg-math-save-and-load.md"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();
    string backupConfigPath = c.getConfigFilePath();
    m8r::Configuration::MathJsLibSupport backupMath = c.getUiEnableMathInMd();
    c.setConfigFilePath(configPath);

    // WHEN: KaTeX is selected, saved and reloaded
    c.setUiEnableMathInMd(m8r::Configuration::MathJsLibSupport::MATH_KATEX);
    configRepresentation.save(c);
    std::unique_ptr<string> katexAsString{m8r::fileToString(c.getConfigFilePath())};
    // THEN
    EXPECT_NE(std::string::npos, katexAsString.get()->find("Enable math support in Markdown: katex"));
    c.setUiEnableMathInMd(m8r::Configuration::MathJsLibSupport::MATH_NO);
    ASSERT_TRUE(configRepresentation.load(c));
    EXPECT_EQ(m8r::Configuration::MathJsLibSupport::MATH_KATEX, c.getUiEnableMathInMd());

    // WHEN: MathJax (legacy) is selected, saved and reloaded
    c.setUiEnableMathInMd(m8r::Configuration::MathJsLibSupport::MATH_MATHJAX);
    configRepresentation.save(c);
    std::unique_ptr<string> mathjaxAsString{m8r::fileToString(c.getConfigFilePath())};
    // THEN
    EXPECT_NE(std::string::npos, mathjaxAsString.get()->find("Enable math support in Markdown: mathjax"));
    c.setUiEnableMathInMd(m8r::Configuration::MathJsLibSupport::MATH_NO);
    ASSERT_TRUE(configRepresentation.load(c));
    EXPECT_EQ(m8r::Configuration::MathJsLibSupport::MATH_MATHJAX, c.getUiEnableMathInMd());

    // cleanup
    c.setConfigFilePath(backupConfigPath);
    c.setUiEnableMathInMd(backupMath);
}

TEST(ConfigurationTestCase, UiLocaleSaveAndLoad)
{
    // GIVEN
    string configPath{"/tmp/cfg-ui-locale-save-and-load.md"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();
    string backupConfigPath = c.getConfigFilePath();
    string backupLocale = c.getUiLocale();
    c.setConfigFilePath(configPath);
    vector<string> locales{
        m8r::UI_LOCALE_SYSTEM,
        m8r::UI_LOCALE_EN_US,
        m8r::UI_LOCALE_CS_CZ,
        m8r::UI_LOCALE_ZH_CN,
        m8r::UI_LOCALE_HI_IN,
        m8r::UI_LOCALE_ES_ES
    };

    for(const string& locale:locales) {
        // WHEN: locale is selected, saved and reloaded
        c.setUiLocale(locale);
        configRepresentation.save(c);
        std::unique_ptr<string> asString{m8r::fileToString(c.getConfigFilePath())};
        c.setUiLocale("");
        bool loaded = configRepresentation.load(c);

        // THEN
        cout << "Locale '" << locale << "' saved and loaded as '" << c.getUiLocale() << "'" << endl;
        EXPECT_NE(std::string::npos, asString.get()->find("Locale: " + locale));
        ASSERT_TRUE(loaded);
        EXPECT_EQ(locale, c.getUiLocale());
    }

    // cleanup
    c.setConfigFilePath(backupConfigPath);
    c.setUiLocale(backupLocale);
}

TEST(ConfigurationTestCase, RecentNotesEditedOnlySaveAndLoad)
{
    // GIVEN
    string configPath{"/tmp/cfg-recent-notes-edited-only-save-and-load.md"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();
    string backupConfigPath = c.getConfigFilePath();
    bool backupEditedOnly = c.isUiRecentNotesEditedOnly();
    c.setConfigFilePath(configPath);

    for(bool editedOnly: {true, false}) {
        // WHEN: mode is selected, saved and reloaded
        c.setUiRecentNotesEditedOnly(editedOnly);
        configRepresentation.save(c);
        std::unique_ptr<string> asString{m8r::fileToString(c.getConfigFilePath())};
        c.setUiRecentNotesEditedOnly(!editedOnly);
        bool loaded = configRepresentation.load(c);

        // THEN
        EXPECT_NE(
            std::string::npos,
            asString.get()->find(string{"Recent notes edited only: "} + (editedOnly?"yes":"no")));
        ASSERT_TRUE(loaded);
        EXPECT_EQ(editedOnly, c.isUiRecentNotesEditedOnly());
    }

    // cleanup
    c.setConfigFilePath(backupConfigPath);
    c.setUiRecentNotesEditedOnly(backupEditedOnly);
}

TEST(ConfigurationTestCase, EditorLineNumbersAndMinimapSaveAndLoad)
{
    // GIVEN
    string configPath{"/tmp/cfg-editor-line-numbers-and-minimap-save-and-load.md"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();
    string backupConfigPath = c.getConfigFilePath();
    bool backupShowLineNumbers = c.isUiEditorShowLineNumbers();
    bool backupShowMinimap = c.isUiEditorShowMinimap();
    c.setConfigFilePath(configPath);

    // nothing, line numbers only, minimap only and both
    for(bool showLineNumbers: {false, true}) {
        for(bool showMinimap: {false, true}) {
            // WHEN: panels are toggled, saved and reloaded
            c.setUiEditorShowLineNumbers(showLineNumbers);
            c.setUiEditorShowMinimap(showMinimap);
            configRepresentation.save(c);
            std::unique_ptr<string> asString{m8r::fileToString(c.getConfigFilePath())};
            c.setUiEditorShowLineNumbers(!showLineNumbers);
            c.setUiEditorShowMinimap(!showMinimap);
            bool loaded = configRepresentation.load(c);

            // THEN
            EXPECT_NE(
                std::string::npos,
                asString.get()->find(string{"Editor line numbers: "} + (showLineNumbers?"yes":"no")));
            EXPECT_NE(
                std::string::npos,
                asString.get()->find(string{"Editor minimap: "} + (showMinimap?"yes":"no")));
            ASSERT_TRUE(loaded);
            EXPECT_EQ(showLineNumbers, c.isUiEditorShowLineNumbers());
            EXPECT_EQ(showMinimap, c.isUiEditorShowMinimap());
        }
    }

    // cleanup
    c.setConfigFilePath(backupConfigPath);
    c.setUiEditorShowLineNumbers(backupShowLineNumbers);
    c.setUiEditorShowMinimap(backupShowMinimap);
}

TEST(ConfigurationTestCase, MathSupportBackwardCompatibleYes)
{
    // GIVEN: a config file written in the deprecated boolean "yes"/"no" format
    // (as produced by MindForger versions before the KaTeX/MathJax tri-state switch)
    string configPath{"/tmp/cfg-math-backward-compat.md"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();
    string backupConfigPath = c.getConfigFilePath();
    m8r::Configuration::MathJsLibSupport backupMath = c.getUiEnableMathInMd();

    c.setConfigFilePath(configPath);
    c.setUiEnableMathInMd(m8r::Configuration::MathJsLibSupport::MATH_NO);
    configRepresentation.save(c);
    std::unique_ptr<string> asString{m8r::fileToString(configPath)};
    string oldStyleContent{*asString};
    string needle{"Enable math support in Markdown: no"};
    string replacement{"Enable math support in Markdown: yes"};
    size_t pos = oldStyleContent.find(needle);
    ASSERT_NE(std::string::npos, pos);
    oldStyleContent.replace(pos, needle.size(), replacement);
    m8r::stringToFile(configPath, oldStyleContent);

    // WHEN: the old boolean-format config is loaded
    ASSERT_TRUE(configRepresentation.load(c));

    // THEN: it migrates to KaTeX - the new, fast, fully-offline default engine
    EXPECT_EQ(m8r::Configuration::MathJsLibSupport::MATH_KATEX, c.getUiEnableMathInMd());

    // cleanup
    c.setConfigFilePath(backupConfigPath);
    c.setUiEnableMathInMd(backupMath);
}

TEST(ConfigurationTestCase, DiagramSupportOnlineMigratesToOffline)
{
    // GIVEN: a config file with the deprecated "online" diagram JS lib setting
    // (the Preferences UI no longer offers "online" - no CDN dependency for diagrams)
    string configPath{"/tmp/cfg-diagram-backward-compat.md"};
    m8r::MarkdownConfigurationRepresentation configRepresentation{};
    m8r::Configuration& c = m8r::Configuration::getInstance();
    string backupConfigPath = c.getConfigFilePath();
    m8r::Configuration::JavaScriptLibSupport backupDiagram = c.getUiEnableDiagramsInMd();

    c.setConfigFilePath(configPath);
    c.setUiEnableDiagramsInMd(m8r::Configuration::JavaScriptLibSupport::OFFLINE);
    configRepresentation.save(c);
    std::unique_ptr<string> asString{m8r::fileToString(configPath)};
    string oldStyleContent{*asString};
    string needle{"Enable diagram support in Markdown: offline"};
    string replacement{"Enable diagram support in Markdown: online"};
    size_t pos = oldStyleContent.find(needle);
    ASSERT_NE(std::string::npos, pos);
    oldStyleContent.replace(pos, needle.size(), replacement);
    m8r::stringToFile(configPath, oldStyleContent);

    // WHEN: the old "online" config is loaded
    ASSERT_TRUE(configRepresentation.load(c));

    // THEN: it migrates to offline - the only JS lib option left in the UI
    EXPECT_EQ(m8r::Configuration::JavaScriptLibSupport::OFFLINE, c.getUiEnableDiagramsInMd());

    // cleanup
    c.setConfigFilePath(backupConfigPath);
    c.setUiEnableDiagramsInMd(backupDiagram);
}

TEST(ConfigurationTestCase, HtmlRenderingWebEngineBackendCanBeToggled)
{
    // GIVEN: a configuration instance
    m8r::Configuration& c = m8r::Configuration::getInstance();
    bool backup = c.isHtmlRenderingWebEngineBackend();

    // WHEN: the legacy Qt WebKit (mfwebkit) build is simulated
    c.setHtmlRenderingWebEngineBackend(false);

    // THEN: the flag reflects the legacy backend so that callers (e.g.
    // HtmlOutlineRepresentation) can skip injecting the ES2015+ highlight.js
    // bundle that the legacy WebKit JS engine cannot safely run
    EXPECT_FALSE(c.isHtmlRenderingWebEngineBackend());

    // cleanup
    c.setHtmlRenderingWebEngineBackend(backup);
}

TEST(ConfigurationTestCase, GatewayKeysStayWithTheirProvider)
{
    // GIVEN
    m8r::LlmProviderConfig provider{};
    // WHEN
    provider.providerType = m8r::WINGMAN_PROVIDER_XINDU;
    // THEN
    EXPECT_STREQ("MINDFORGER_XINDU_API_KEY", provider.apiKeyVariable());
    EXPECT_TRUE(provider.effectiveApiKey().empty());
    provider.apiKey = " \t\n";
    EXPECT_TRUE(provider.effectiveApiKey().empty());
    provider.apiKey = "  fixture-key  ";
    EXPECT_EQ("fixture-key", provider.effectiveApiKey());

    provider.providerType = m8r::WINGMAN_PROVIDER_OPENROUTER;
    EXPECT_STREQ("MINDFORGER_OPENROUTER_API_KEY", provider.apiKeyVariable());
    provider.providerType = m8r::WINGMAN_PROVIDER_OPENAI;
    EXPECT_STREQ("MINDFORGER_OPENAI_API_KEY", provider.apiKeyVariable());
}

TEST(ConfigurationTestCase, XinduAndOpenRouterRoundTripIndependently)
{
    // GIVEN
    m8r::MarkdownConfigurationRepresentation format{};
    auto& config = m8r::Configuration::getInstance();
    const auto oldPath = config.getConfigFilePath();
    const auto oldProviders = config.getLlmProviders();
    const auto oldActive = config.getActiveLlmProviderId();
    m8r::TestSandbox box{"", true};
    m8r::MarkdownRepositoryConfigurationRepresentation repositoryFormat{};
    const bool hadRepository = config.isActiveRepository();
    if(!hadRepository) {
        auto* repo = m8r::RepositoryIndexer::getRepositoryForPath(box.repositoryPath);
        config.setActiveRepository(config.addRepository(repo), repositoryFormat);
    }
    config.setConfigFilePath(box.configPath);

    m8r::LlmProviderConfig router{};
    router.id = "openrouter-existing";
    router.providerType = m8r::WINGMAN_PROVIDER_OPENROUTER;
    router.displayName = "Existing gateway";
    router.apiKey = "router-fixture";
    router.llmModel = "openrouter/free";
    m8r::LlmProviderConfig xindu{};
    xindu.id = "xindu-fixture";
    xindu.providerType = m8r::WINGMAN_PROVIDER_XINDU;
    xindu.displayName = "Xindu";
    xindu.useEnvVar = true;
    xindu.llmModel = "claude-opus-5-6";
    config.setLlmProviders({router, xindu});
    config.setActiveLlmProvider(router.id);
    // WHEN
    format.save(config);
    config.setLlmProviders({});
    EXPECT_TRUE(format.load(config));
    // THEN
    EXPECT_EQ(router.id, config.getActiveLlmProviderId());
    const auto* gateway = config.getLlmProviderById(xindu.id);
    const auto* existing = config.getLlmProviderById(router.id);
    EXPECT_NE(nullptr, gateway);
    EXPECT_NE(nullptr, existing);
    if(gateway && existing) {
        EXPECT_EQ(m8r::WINGMAN_PROVIDER_XINDU, gateway->providerType);
        EXPECT_TRUE(gateway->useEnvVar);
        EXPECT_TRUE(gateway->apiKey.empty());
        EXPECT_EQ(xindu.llmModel, gateway->llmModel);
        EXPECT_EQ(m8r::WINGMAN_PROVIDER_OPENROUTER, existing->providerType);
        EXPECT_EQ(router.apiKey, existing->apiKey);
    }

    if(!hadRepository) {
        config.clear();
    }
    config.setLlmProviders(oldProviders);
    config.setActiveLlmProvider(oldActive);
    config.setConfigFilePath(oldPath);
}
