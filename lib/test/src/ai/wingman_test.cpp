/*
 wingman_test.cpp     MindForger application test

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
#include <chrono>
#include <string>
#include <thread>

#if !defined(__APPLE__) && !defined(_WIN32)
  #include <arpa/inet.h>
  #include <sys/socket.h>
  #include <unistd.h>
#endif

#include <gtest/gtest.h>

#include "../../../src/mind/ai/llm/openai_wingman.h"
#include "../../../src/mind/ai/llm/openrouter_wingman.h"
#include "../../../src/mind/ai/llm/ollama_wingman.h"

using namespace std;

TEST(WingmanTestCase, ConstructionDoesNotContactLlmProvider)
{
    // GIVEN an API key which is never used (no network access is expected)
    string apiKey{"sk-unit-test-key-never-used"};

    // WHEN Wingmen are constructed (as at MindForger startup)
    m8r::OpenAiWingman openAiWingman{apiKey};
    m8r::OpenRouterWingman openRouterWingman{apiKey};
    m8r::OllamaWingman ollamaWingman{"http://localhost:11434"};

    // THEN models were NOT listed - any listing (even a failed one, which
    // falls back to default models) would fill the OpenAI models cache
    EXPECT_TRUE(openAiWingman.getModels().empty());
    EXPECT_FALSE(openAiWingman.didLastListModelsSucceed());
    EXPECT_FALSE(openRouterWingman.didLastListModelsSucceed());
    EXPECT_FALSE(ollamaWingman.didLastListModelsSucceed());
}

#if !defined(__APPLE__) && !defined(_WIN32)
TEST(WingmanTestCase, RunningRequestCanBeStopped)
{
    // GIVEN local LLM provider which never answers
    int server = socket(AF_INET, SOCK_STREAM, 0);
    ASSERT_GE(server, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof(address);
    ASSERT_EQ(0, bind(server, reinterpret_cast<sockaddr*>(&address), size));
    ASSERT_EQ(0, listen(server, 1));
    ASSERT_EQ(0, getsockname(server, reinterpret_cast<sockaddr*>(&address), &size));
    m8r::OllamaWingman wingman{
        "http://127.0.0.1:" + std::to_string(ntohs(address.sin_port))};
    m8r::CommandWingmanChat command{};
    command.prompt = "question";
    command.stop = make_shared<atomic<bool>>(false);

    // WHEN the request is stopped from another thread
    auto begin = chrono::steady_clock::now();
    thread user{[&command]() {
        this_thread::sleep_for(chrono::milliseconds(200));
        *command.stop = true;
    }};
    wingman.chat(command);
    user.join();
    close(server);

    // THEN it ends w/ an error soon
    EXPECT_TRUE(command.isStopped());
    EXPECT_EQ(m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR, command.status);
    EXPECT_TRUE(command.answerMarkdown.empty());
    auto elapsed = chrono::steady_clock::now() - begin;
    EXPECT_GE(elapsed, chrono::milliseconds(200));
    EXPECT_LT(elapsed, chrono::seconds(5));
}
#endif
