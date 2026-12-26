/*
 openai_wingman.cpp     MindForger thinking notebook

 Copyright (C) 2016-2026 Martin Dvorak <martin.dvorak@mindforger.com>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program. If not, see <http://www.gnu.org/licenses/>.
*/
#include "openai_wingman.h"

#include "../../../representations/json/nlohmann/json.hpp"

#include "../../../gear/string_utils.h"

namespace m8r {

using namespace std;


// OpenAI models: "gpt-3.5-turbo" and "gpt-4" are aliases for the latest models
const std::string LLM_GPT_35_TURBO=string{"gpt-3.5-turbo"};
const std::string LLM_GPT_4=string{"gpt-4"};

/*
 * cURL callback for writing data to string.
 */

size_t openaiCurlWriteCallback(void* contents, size_t size, size_t nmemb, std::string* output) {
    size_t totalSize = size * nmemb;
    output->append((char*)contents, totalSize);
    return totalSize;
}

/*
 * OpenAi Wingman class implementation.
 */

OpenAiWingman::OpenAiWingman(const std::string& apiKey)
    : Wingman(WingmanLlmProviders::WINGMAN_PROVIDER_OPENAI),
      apiKey{apiKey},
      llmModels{},
      defaultLlmModel{LLM_GPT_35_TURBO},
      lastListModelsSucceeded{false}
{
    // never log the raw API key - debug logs get shared for troubleshooting
    MF_DEBUG(
        "OpenAiWingman::OpenAiWingman() apiKey configured: "
        << boolalpha << !this->apiKey.empty() << endl);

    // models are NOT listed here: constructor must NOT contact the API
    // (e.g. at MindForger startup) - use listModels() when they are needed
}

OpenAiWingman::~OpenAiWingman()
{
}

std::vector<std::string>& OpenAiWingman::listModels()
{
    llmModels.clear();

    // try to fetch models from OpenAI API
    try {
        listModelsHttpGet();
    } catch (...) {
        MF_DEBUG("OpenAiWingman::listModels() failed to fetch from API, using defaults" << endl);
    }
    
    // if API call failed or returned no models, use defaults
    if (llmModels.empty()) {
        llmModels.push_back(LLM_GPT_35_TURBO);
        llmModels.push_back(LLM_GPT_4);
    }

    return llmModels;
}

void OpenAiWingman::listModelsHttpGet()
{
    lastListModelsSucceeded = false;

    string url = "https://api.openai.com/v1/models";

    MF_DEBUG("OpenAiWingman::listModelsHttpGet() url: " << url << endl);
    
#if !defined(__APPLE__) && !defined(_WIN32)
    CURL* curl = curl_easy_init();
    if (!curl) {
        return;
    }
#endif

    string responseString;
    
#if defined(_WIN32) || defined(__APPLE__)
    QNetworkAccessManager networkManager;
    
    QNetworkRequest request(QUrl(QString::fromStdString(url)));
    request.setHeader(
        QNetworkRequest::ContentTypeHeader,
        "application/json");
    request.setRawHeader(
        "Authorization",
        "Bearer " + QString::fromStdString(this->apiKey).toUtf8());
    
    QNetworkReply* reply = networkManager.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer::singleShot(LIST_MODELS_TIMEOUT_SECONDS*1000, reply, &QNetworkReply::abort);
    loop.exec();
    
    auto error = reply->error();
    if (error != QNetworkReply::NoError) {
        MF_DEBUG("OpenAiWingman::listModelsHttpGet() error: " << reply->errorString().toStdString() << endl);
        reply->deleteLater();
        return;
    }
    
    QByteArray read = reply->readAll();
    responseString = QString{read}.toStdString();
    reply->deleteLater();
#else
    // CURL implementation
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1);
    curl_easy_setopt(
        curl, CURLOPT_TIMEOUT, static_cast<long>(LIST_MODELS_TIMEOUT_SECONDS));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, openaiCurlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseString);
    
    struct curl_slist* headers = NULL;
    headers = curl_slist_append(
        headers,
        ("Authorization: Bearer " + this->apiKey).c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    
    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    
    if (res != CURLE_OK) {
        MF_DEBUG("OpenAiWingman::listModelsHttpGet() error: " << curl_easy_strerror(res) << endl);
        return;
    }
#endif

    // parse JSON response
    nlohmann::json httpResponseJson;
    try {
        httpResponseJson = nlohmann::json::parse(responseString);
    } catch (...) {
        MF_DEBUG(
            "Error: unable to parse OpenAI models JSON response:" << endl <<
            "'" << responseString << "'" << endl
        );
        return;
    }
    
    MF_DEBUG(
        "OpenAiWingman::listModelsHttpGet() parsed response:" << endl
        << ">>>"
        << httpResponseJson.dump(4)
        << "<<<"
        << endl);

    // OpenAI returns HTTP 200 with a JSON error body (e.g. bad API key), so a
    // successful parse alone doesn't mean success - a "data" array does
    if (httpResponseJson.contains("data")) {
        lastListModelsSucceeded = true;
        for (const auto& item : httpResponseJson["data"].items()) {
            if (item.value().contains("id")) {
                string modelId = item.value()["id"];
                // filter to only include GPT models (optional)
                if (modelId.find("gpt") != string::npos) {
                    llmModels.push_back(modelId);
                    MF_DEBUG("  Added model: " << modelId << endl);
                }
            }
        }
    }
}

string OpenAiWingman::chatRequest(
    const string& llmModel, const CommandWingmanChat& command)
{
    string escapedPrompt{command.prompt};
    if(!command.isStructured()) {
        replaceAll("\n", " ", escapedPrompt);
        replaceAll("\"", "\\\"", escapedPrompt);
    }
    nlohmann::json messageSystemJSon{};
    // system (instruct LLM who it is), user (user prompts), assistant (LLM answers)
    messageSystemJSon["role"] = "system";
    messageSystemJSon["content"] =
        command.system.empty() ? "You are a helpful assistant." : command.system;
    nlohmann::json messageUserJSon{};
    messageUserJSon["role"] = "user";
    messageUserJSon["content"] = escapedPrompt;

    nlohmann::json requestJSon;
    requestJSon["model"] = llmModel;
    requestJSon["messages"] =
        nlohmann::json::array({messageSystemJSon, messageUserJSon});
    if(command.isStructured()) {
        // structured outputs - not strict: strict mode rejects some keywords
        // (minItems); answers are validated anyway
        requestJSon["response_format"] = {
            {"type", "json_schema"},
            {"json_schema",
             {{"name", "answer"},
              {"strict", false},
              {"schema", nlohmann::json::parse(command.formatSchema)}}}};
        // no temperature: reasoning models (e.g. gpt-5 and newer) reject anything but
        // the default - the schema constrains the answer and MindForger validates it
    }
    return requestJSon.dump(4, ' ', false, nlohmann::json::error_handler_t::replace);
}

// TODO refactor to parent class so that all wingmans can use it
/**
 * OpenAI cURL GET request.
 *
 * @see https://platform.openai.com/docs/guides/text-generation/chat-completions-api?lang=curl
 * @see https://github.com/nlohmann/json?tab=readme-ov-file
 * @see https://json.nlohmann.me/
 */
void OpenAiWingman::curlGet(CommandWingmanChat& command) {
#if !defined(__APPLE__) && !defined(_WIN32)
    CURL* curl = curl_easy_init();
    if (curl) {
#endif

        /*
        OpenAI API JSon request example (see unit test):

        {
            "messages": [
                {
                    "content": "You are a helpful assistant.",
                    "role": "system"
                },
                {
                    "content": "Hey hello! I'm MindForger user - how can you help me?",
                    "role": "user"
                }
            ],
            "model": "gpt-3.5-turbo"
        }

        */
        string requestJSonStr = chatRequest(llmModel, command);

        MF_DEBUG(
            "OpenAiWingman::curlGet() promptJSon:" << endl
            << ">>>"
            << requestJSonStr
            << "<<<"
            << endl);

        // TODO this must be refactored to parent class so that all Wingmans can use it
#if defined(_WIN32) || defined(__APPLE__)
        /* Qt Networking examples:
         *
         * - https://forum.qt.io/topic/116601/qnetworkaccessmanager-reply-is-always-empty/7
         * - https://community.openai.com/t/qt-interface-w-chatgpt-api/354900
         * - https://gist.github.com/FONQRI/d8fb13150c1e6760f1b1617730559418
         */

        QNetworkAccessManager networkManager;

        QNetworkRequest request(QUrl("https://api.openai.com/v1/chat/completions"));
        request.setHeader(
            QNetworkRequest::ContentTypeHeader,
            "application/json");
        request.setRawHeader(
            "Authorization",
            "Bearer " + QString::fromStdString(apiKey).toUtf8());

        QNetworkReply* reply = networkManager.post(
            request,
            requestJSonStr.c_str()
        );
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QTimer stopTimer;
        QObject::connect(&stopTimer, &QTimer::timeout, reply, [&command, reply]() {
            if(command.isStopped()) reply->abort();
        });
        stopTimer.start(250);
        loop.exec();
        stopTimer.stop();

        command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK;

        // response: error handling
        auto error = reply->error();
        if(error != QNetworkReply::NoError) {
            command.errorMessage =
                "Error: request to OpenAI Wingman provider failed due a network error - " +
                reply->errorString().toStdString();
            MF_DEBUG(command.errorMessage << endl);
            command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        }
        QByteArray read;
        if(command.status == m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK) {
            read = reply->readAll();

            if(read.isEmpty()) {
                command.errorMessage =
                    "Error: Request to OpenAI Wingman provider failed - response is empty'";
                MF_DEBUG(command.errorMessage << endl);
                command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
            }
        }

        // response: successful response processing
        if(command.status == m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK) {
            QString qCommandResponse = QString{read};
            command.httpResponse = qCommandResponse.toStdString();
            command.errorMessage.clear();
            command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
            MF_DEBUG(
                "Successful OpenAI Wingman provider response:" << endl <<
                "  '" << command.httpResponse << "'" << endl);
        }
        reply->deleteLater();
#else
        // TODO refactor this section to a generic CURL call which gets: URL, body as C string and returns httpResponse

        // set up cURL options
        command.httpResponse.clear();
        curl_easy_setopt(
            curl, CURLOPT_URL,
            "https://api.openai.com/v1/chat/completions");
        curl_easy_setopt(
            curl, CURLOPT_POSTFIELDS,
            requestJSonStr.c_str());
        curl_easy_setopt(
            curl, CURLOPT_WRITEFUNCTION,
            openaiCurlWriteCallback);
        curl_easy_setopt(
            curl, CURLOPT_WRITEDATA,
            &command.httpResponse);
        makeStoppable(curl, command);

        struct curl_slist* headers = NULL;
        headers = curl_slist_append(
            headers,
            ("Authorization: Bearer " + this->apiKey).c_str());
        headers = curl_slist_append(
            headers, "Content-Type: application/json");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        // perform the request
        CURLcode res = curl_easy_perform(curl);

        // clean up
        curl_easy_cleanup(curl);
        curl_slist_free_all(headers);

        if (res != CURLE_OK) {
            command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
            command.errorMessage = curl_easy_strerror(res);
        } else {
            command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
        }
#endif

        // finish error handling (shared by QNetwork/CURL)
        if(command.status == WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR) {
            std::cerr <<
            "Error: Wingman OpenAI cURL/QtNetwork request failed (error message/HTTP response):" << endl <<
             "  '" << command.errorMessage << "'" << endl <<
             "  '" << command.httpResponse << "'" << endl;

            command.httpResponse.clear();
            command.answerMarkdown.clear();
            command.answerTokens = 0;
            command.answerLlmModel = llmModel.size()>0? llmModel: defaultLlmModel;

            return;
        }

        // parse JSon
        /*
        OpenAI API JSon response example:
        {
            "id": "chatcmpl-8gspbsufrxF42A6JfaiwuxoitQ1fT",
            "object": "chat.completion",
            "created": 1705231239,
            "model": "gpt-3.5-turbo-0613",
            "choices": [
                {
                "index": 0,
                "message": {
                    "role": "assistant",
                    "content": "...LLM answer...",
                },
                "logprobs": null,
                "finish_reason": "stop"
                }
            ],
            "usage": {
                "prompt_tokens": 26,
                "completion_tokens": 491,
                "total_tokens": 517
            },
            "system_fingerprint": null
        }
        */

        // parse response string to JSon object
        nlohmann::json httpResponseJSon;
        try {
            httpResponseJSon = nlohmann::json::parse(command.httpResponse);
        } catch (...) {
            // catch ALL exceptions
            MF_DEBUG(
                "Error: unable to parse OpenAI JSon response:" << endl <<
                "'" << command.httpResponse << "'" << endl
            );

            command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
            command.errorMessage = "Error: unable to parse OpenAI JSon response: '" + command.httpResponse + "'";
            command.answerMarkdown.clear();
            command.answerTokens = 0;
            command.answerLlmModel = llmModel;

            return;
        }

        MF_DEBUG(
            "OpenAiWingman::curlGet() parsed response:" << endl
            << ">>>"
            << httpResponseJSon.dump(4)
            << "<<<"
            << endl);

        MF_DEBUG("OpenAiWingman::curlGet() fields:" << endl);
        if(httpResponseJSon.contains("model")) {
            httpResponseJSon["model"].get_to(command.answerLlmModel);
            MF_DEBUG("  model: " << command.answerLlmModel << endl);
        }
        if(httpResponseJSon.contains("usage")) {
            if(httpResponseJSon["usage"].contains("prompt_tokens")) {
                httpResponseJSon["usage"]["prompt_tokens"].get_to(command.promptTokens);
                MF_DEBUG("  prompt_tokens: " << command.promptTokens << endl);
            }
            if(httpResponseJSon["usage"].contains("completion_tokens")) {
                httpResponseJSon["usage"]["completion_tokens"].get_to(command.answerTokens);
                MF_DEBUG("  answer_tokens: " << command.answerTokens << endl);
            }
        }
        if(httpResponseJSon.contains("choices")
            && httpResponseJSon["choices"].size() > 0
        ) {
            // TODO get the last choice rather than the first one
            auto choice = httpResponseJSon["choices"][0];
            if(choice.contains("message")
                && choice["message"].contains("content")
            ) {
                choice["message"]["content"].get_to(command.answerMarkdown);
                // TODO ask GPT for HTML formatted response
                if(!command.isStructured()) {
                    m8r::replaceAll(
                        "\n",
                        "<br/>",
                        command.answerMarkdown);
                }
                MF_DEBUG("  answer (HTML): " << command.answerMarkdown << endl);
            }
            if(choice.contains("finish_reason")) {
                string statusStr{};
                choice["finish_reason"].get_to(statusStr);
                if(statusStr == "stop") {
                    command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
                } else {
                    command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
                    command.errorMessage.assign(
                        "OpenAI API HTTP required failed with finish_reason: "
                        + statusStr);
                    command.answerMarkdown.clear();
                    command.answerTokens = 0;
                    command.answerLlmModel = llmModel;
                }
                MF_DEBUG("  status: " << command.status << endl);
            }
        } else {
            command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
            command.answerMarkdown.clear();
            command.answerTokens = 0;
            command.answerLlmModel = llmModel;
            if(
                httpResponseJSon.contains("error")
                && httpResponseJSon["error"].contains("message")
            ) {
                httpResponseJSon["error"]["message"].get_to(command.errorMessage);
            } else {
                command.errorMessage.assign(
                    "No choices in the OpenAI API HTTP response");
            }
        }
#if !defined(__APPLE__) && !defined(_WIN32)
    }
    else {
        command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        command.errorMessage.assign(
            "OpenAI API HTTP request failed: unable to initialize cURL");
    }
#endif
}

void OpenAiWingman::chat(CommandWingmanChat& command) {
    MF_DEBUG("OpenAiWingman::chat() prompt:" << endl << command.prompt << endl);

    curlGet(command);

    MF_DEBUG("OpenAiWingman::chat() answer:" << endl << command.answerMarkdown << endl);
}

} // m8r namespace
