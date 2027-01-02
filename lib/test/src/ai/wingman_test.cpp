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
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if !defined(__APPLE__) && !defined(_WIN32)
  #include <arpa/inet.h>
  #include <sys/socket.h>
  #include <unistd.h>
#endif

#include <gtest/gtest.h>

#include "../../../src/gear/http_utils.h"
#include "../../../src/mind/ai/llm/openai_compatible_wingman.h"
#include "../../../src/mind/ai/llm/openai_wingman.h"
#include "../../../src/mind/ai/llm/openrouter_wingman.h"
#include "../../../src/mind/ai/llm/ollama_wingman.h"
#include "../../../src/mind/mind.h"

using namespace std;

#if !defined(__APPLE__) && !defined(_WIN32)
namespace {

/**
 * @brief Local HTTP server which gives the same response to one request.
 */
class FakeServer
{
    int server;
    sockaddr_in address;
    thread worker;

public:
    explicit FakeServer(const string& body, const string& status = "200 OK")
        : server{socket(AF_INET, SOCK_STREAM, 0)},
          address{}
    {
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t size = sizeof(address);
        EXPECT_EQ(0, ::bind(server, reinterpret_cast<sockaddr*>(&address), size));
        EXPECT_EQ(0, listen(server, 1));
        getsockname(server, reinterpret_cast<sockaddr*>(&address), &size);
        const string response = "HTTP/1.1 " + status + "\r\nConnection: close\r\n"
            + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
        worker = thread{[this, response]() {
            const int client = accept(server, nullptr, nullptr);
            if(client < 0) return;
            char request[65536];
            if(recv(client, request, sizeof(request), 0) > 0) {
                // the client might give up sooner
                for(size_t sent=0; sent<response.size();) {
                    const ssize_t n = send(
                        client, response.data() + sent, response.size() - sent,
                        MSG_NOSIGNAL);
                    if(n <= 0) break;
                    sent += static_cast<size_t>(n);
                }
            }
            close(client);
        }};
    }
    FakeServer(const FakeServer&) = delete;
    FakeServer& operator=(const FakeServer&) = delete;
    ~FakeServer()
    {
        // a server which nobody asked stops waiting
        shutdown(server, SHUT_RDWR);
        worker.join();
        close(server);
    }

    string getUrl() const
    {
        return "http://127.0.0.1:" + std::to_string(ntohs(address.sin_port));
    }
};

m8r::CommandWingmanChat askOpenAi(const string& body, const string& status = "200 OK")
{
    FakeServer server{body, status};
    m8r::OpenAiCompatibleWingman wingman{
        m8r::WingmanLlmProviders::WINGMAN_PROVIDER_OPENAI, server.getUrl(), "key",
        {"default"}};
    m8r::CommandWingmanChat command{};
    command.prompt = "question";
    wingman.chat(command);
    return command;
}

} // anonymous namespace
#endif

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

TEST(WingmanTestCase, UnexpectedAnswerIsAnError)
{
    // GIVEN providers whose answers are valid JSON, but not what the API promises
    m8r::Configuration& config = m8r::Configuration::getInstance();
    config.clear();
    config.setConfigFilePath("/tmp/cfg-wingman-test.md");
    const vector<string> answers{
        R"({"response": null})", R"({"response": {"a": 1}})", "[]", "null", "{", ""};

    for(const string& answer:answers) {
        FakeServer server{answer};
        m8r::LlmProviderConfig provider{};
        provider.id = "fake " + answer;
        provider.providerType = m8r::WingmanLlmProviders::WINGMAN_PROVIDER_OLLAMA;
        provider.url = server.getUrl();
        provider.llmModel = "model";
        config.addLlmProvider(provider);
        config.setActiveLlmProvider(provider.id);
        m8r::Mind mind{config};
        m8r::CommandWingmanChat command{};
        command.prompt = "question";

        // WHEN Wingman is asked THEN it is an error, not an exception
        EXPECT_NO_THROW(mind.wingmanChat(command)) << answer;
        EXPECT_EQ(m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR, command.status)
            << answer;
        EXPECT_FALSE(command.errorMessage.empty()) << answer;
        EXPECT_TRUE(command.answerMarkdown.empty()) << answer;
    }
    config.clear();
}

TEST(WingmanTestCase, OpenAiCompatibleAnswers)
{
    // GIVEN / WHEN complete answer
    m8r::CommandWingmanChat command = askOpenAi(
        R"({"model": "m", "choices": [{"message": {"content": "a\nb"},)"
        R"("finish_reason": "stop"}],)"
        R"("usage": {"prompt_tokens": 2, "completion_tokens": 3}})");
    // THEN
    EXPECT_EQ(m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK, command.status);
    EXPECT_EQ("a<br/>b", command.answerMarkdown);
    EXPECT_EQ("m", command.answerLlmModel);
    EXPECT_EQ(2, command.promptTokens);
    EXPECT_EQ(3, command.answerTokens);

    // WHEN what is for information only is not known THEN the answer is used
    command = askOpenAi(
        R"({"model": null, "usage": null,)"
        R"("choices": [{"message": {"content": "a"}, "finish_reason": null}]})");
    EXPECT_EQ(m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK, command.status);
    EXPECT_EQ("a", command.answerMarkdown);

    // WHEN the answer is cut THEN it is an error
    command = askOpenAi(
        R"({"choices": [{"message": {"content": "a"}, "finish_reason": "length"}]})");
    EXPECT_EQ(m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR, command.status);
    EXPECT_TRUE(command.answerMarkdown.empty());

    // WHEN the provider refuses the request THEN its reason is shown
    command = askOpenAi(
        R"({"error": {"message": "bad key"}})", "401 Unauthorized");
    EXPECT_EQ(m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR, command.status);
    EXPECT_EQ("bad key", command.errorMessage);
}

TEST(WingmanTestCase, ListModels)
{
    // GIVEN provider w/ a model w/o a name
    FakeServer server{R"({"data": [{"id": "a"}, {"id": null}, {"id": "b"}]})"};
    m8r::OpenAiCompatibleWingman wingman{
        m8r::WingmanLlmProviders::WINGMAN_PROVIDER_OPENAI, server.getUrl(), "key",
        {"default"}};

    // WHEN / THEN
    EXPECT_EQ((vector<string>{"a", "b"}), wingman.listModels());
    EXPECT_TRUE(wingman.didLastListModelsSucceed());

    // WHEN the provider returns an error THEN default models are offered
    FakeServer failing{R"({"error": "bad key"})"};
    m8r::OpenAiCompatibleWingman failed{
        m8r::WingmanLlmProviders::WINGMAN_PROVIDER_OPENAI, failing.getUrl(), "key",
        {"default"}};
    EXPECT_EQ(vector<string>{"default"}, failed.listModels());
    EXPECT_FALSE(failed.didLastListModelsSucceed());
}

TEST(WingmanTestCase, TooBigResponseIsRefused)
{
    // GIVEN server which sends more than any reasonable answer has
    FakeServer server{string(m8r::HTTP_MAX_RESPONSE_BYTES + 1, 'a')};
    atomic<bool> stop{false};

    // WHEN
    const m8r::HttpResponse response = m8r::httpGet(server.getUrl(), stop);

    // THEN
    EXPECT_TRUE(response.body.empty());
    EXPECT_FALSE(response.error.empty());
}
#endif
