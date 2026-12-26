/*
 ollama_wingman.cpp     MindForger thinking notebook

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
#include "ollama_wingman.h"

#include "../../../representations/json/nlohmann/json.hpp"

#include "../../../gear/string_utils.h"

namespace m8r {

using namespace std;

/*
 * cURL callback for writing data to string.
 */

size_t ollamaCurlWriteCallback(void* contents, size_t size, size_t nmemb, std::string* output) {
    size_t totalSize = size * nmemb;
    output->append((char*)contents, totalSize);
    return totalSize;
}

/*
 * Ollama Wingman class implementation.
 */

int OllamaWingman::contextSizeFor(size_t promptBytes)
{
    // default of Ollama, a longer prompt is silently cut
    const size_t DEFAULT_CONTEXT{4096};
    const size_t ANSWER_TOKENS{1024};
    // pessimistic estimate - IDs and non-English texts have short tokens
    const size_t BYTES_PER_TOKEN{3};
    size_t needed = promptBytes/BYTES_PER_TOKEN + ANSWER_TOKENS;
    if(needed <= DEFAULT_CONTEXT) {
        return 0;
    }
    size_t context{DEFAULT_CONTEXT};
    // steps, so that Ollama does not reload the model for every prompt
    while(context < needed) context *= 2;
    return static_cast<int>(context);
}

OllamaWingman::OllamaWingman(const string& url)
    : Wingman(WingmanLlmProviders::WINGMAN_PROVIDER_OLLAMA),
      url{url},
      llmModels{},
      lastListModelsSucceeded{false}
{
}

OllamaWingman::~OllamaWingman()
{
}

void OllamaWingman::listModelsHttpGet() {
    lastListModelsSucceeded = false;

    string url =
        this->url +
        (stringEndsWith(this->url, "/")?"":"/") +
        "api/tags";

    MF_DEBUG("    ollama: listModelsHttpGet() url: " << url << endl);

    string responseString;

#if defined(_WIN32) || defined(__APPLE__)
    QNetworkAccessManager networkManager;

    QNetworkRequest request(QUrl(QString::fromStdString(url)));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply* reply = networkManager.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer::singleShot(LIST_MODELS_TIMEOUT_SECONDS*1000, reply, &QNetworkReply::abort);
    loop.exec();

    auto error = reply->error();
    if(error != QNetworkReply::NoError) {
        MF_DEBUG(
            "    ollama: listModelsHttpGet() error: "
            << reply->errorString().toStdString() << endl);
        reply->deleteLater();
        return;
    }
    QByteArray read = reply->readAll();
    responseString = QString{read}.toStdString();
    reply->deleteLater();
#else
    CURL* curl = curl_easy_init();
    if(!curl) {
        MF_DEBUG("    ollama: listModelsHttpGet() failed to init CURL" << endl);
        return;
    }

    std::string headerString;
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1);
    curl_easy_setopt(
        curl, CURLOPT_TIMEOUT, static_cast<long>(LIST_MODELS_TIMEOUT_SECONDS));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 50L);
    curl_easy_setopt(curl, CURLOPT_TCP_KEEPALIVE, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ollamaCurlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseString);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &headerString);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if(res != CURLE_OK) {
        MF_DEBUG(
            "    ollama: listModelsHttpGet() error: "
            << curl_easy_strerror(res) << endl);
        return;
    }
#endif

    MF_DEBUG("    ollama: listModelsHttpGet() response: '" << responseString << "'" << endl);

    // parse JSON response
    /*
    {
        "models": [
            {
                "name": "llama2:latest",
                "model": "llama2:latest",
                ...
            },
        ...
    }
    */
    nlohmann::json httpResponseJSon;
    try {
        httpResponseJSon = nlohmann::json::parse(responseString);
    } catch (...) {
        MF_DEBUG(
            "Error: unable to parse ollama models JSon response:" << endl <<
            "'" << responseString << "'" << endl
        );
        return;
    }

    MF_DEBUG(
        "OllamaWingman::listModelsHttpGet() parsed response:" << endl
        << ">>>" << httpResponseJSon.dump(4) << "<<<" << endl);

    // a "models" array (even if empty) means the server responded correctly -
    // a server with no models installed is still a successful connection
    if(httpResponseJSon.contains("models")) {
        lastListModelsSucceeded = true;
        for(const auto& item : httpResponseJSon["models"].items()) {
            if(item.value().contains("name")) {
                string llmModelName{item.value()["name"]};
                MF_DEBUG("    name: " << llmModelName << endl);
                this->llmModels.push_back(llmModelName);
            }
        }
    }

    MF_DEBUG("    DONE ollama: listModelsHttpGet() url: " << url << endl);
}

/**
 * cURL / Qt Network POST request.
 *
 * @see https://github.com/ollama/ollama/blob/main/docs/api.md#generate-a-completion
 * @see https://github.com/ollama/ollama/blob/main/docs/api.md#list-local-models
 * @see https://ollama.com/library/llama2
 * @see https://json.nlohmann.me/
 */
void OllamaWingman::chatHttpPost(CommandWingmanChat& command) {
#if !defined(__APPLE__) && !defined(_WIN32)
    CURL* curl = curl_easy_init();
    if (curl) {
#endif
        string escapedPrompt{command.prompt};
        replaceAll("\n", " ", escapedPrompt);
        replaceAll("\"", "\\\"", escapedPrompt);

        /*
        ollama API JSon request example - chat vs. generate answer:

        curl -X POST http://localhost:11434/api/generate -d '{
            "model": "llama2",
            "prompt":"Why is the sky blue?",
            "stream": false
        }'

        */
        nlohmann::json requestJSon;
        requestJSon["model"] = llmModel;
        requestJSon["prompt"] = command.isStructured() ? command.prompt : escapedPrompt;
        requestJSon["stream"] = false;
        if(!command.system.empty()) {
            requestJSon["system"] = command.system;
        }
        if(command.isStructured()) {
            // constrained decoding: the answer is valid JSON of the schema
            // (deterministic, no reasoning trace)
            requestJSon["format"] = nlohmann::json::parse(command.formatSchema);
            requestJSon["think"] = false;
            requestJSon["options"] = {{"temperature", 0}};
            int contextSize =
                contextSizeFor(command.system.size() + command.prompt.size());
            if(contextSize) {
                requestJSon["options"]["num_ctx"] = contextSize;
            }
        }

        string requestJSonStr = requestJSon.dump(
            4, ' ', false, nlohmann::json::error_handler_t::replace);

        string url =
            this->url +
            (stringEndsWith(this->url, "/")?"":"/") +
            "api/generate";

        MF_DEBUG(
            "OllamaWingman::curlPost() promptJSon: " << url << endl
            << ">>>"
            << requestJSonStr
            << "<<<"
            << endl);

#if defined(_WIN32) || defined(__APPLE__)
        QNetworkAccessManager networkManager;

        QNetworkRequest request(QUrl(QString::fromStdString(url)));
        request.setHeader(
            QNetworkRequest::ContentTypeHeader,
            "application/json");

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
                "Error: request to ollama Wingman provider failed due a network error - " +
                reply->errorString().toStdString();
            MF_DEBUG(command.errorMessage << endl);
            command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        }
        QByteArray read;
        if(command.status == m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK) {
            read = reply->readAll();

            if(read.isEmpty()) {
                command.errorMessage =
                    "Error: Request to ollama Wingman provider failed - response is empty'";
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
                "Successful ollama Wingman provider response:" << endl <<
                "  '" << command.httpResponse << "'" << endl);
        }
        reply->deleteLater();
#else
        // set up cURL options: POST
        command.httpResponse.clear();
        curl_easy_setopt(
            curl, CURLOPT_URL,
            url.c_str());
        curl_easy_setopt(
            curl, CURLOPT_POSTFIELDS,
            requestJSonStr.c_str());
        curl_easy_setopt(
            curl, CURLOPT_WRITEFUNCTION,
            ollamaCurlWriteCallback);
        curl_easy_setopt(
            curl, CURLOPT_WRITEDATA,
            &command.httpResponse);
        makeStoppable(curl, command);

        // perform POST request
        CURLcode res = curl_easy_perform(curl);

        // clean up
        curl_easy_cleanup(curl);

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
            "Error: Wingman ollama cURL/QtNetwork request failed (error message/HTTP response):" << endl <<
             "  '" << command.errorMessage << "'" << endl <<
             "  '" << command.httpResponse << "'" << endl;

            command.httpResponse.clear();
            command.answerMarkdown.clear();
            command.answerTokens = 0;
            command.answerLlmModel = llmModel;

            return;
        }

        // parse JSon
        /*
        ollama API JSon response example:

        {
            "model": "llama2",
            "created_at": "2023-08-04T19:22:45.499127Z",
            "response": "The sky is blue because it is the color of the sky.",
            "done": true,
            "context": [1, 2, 3],
            "total_duration": 5043500667,
            "load_duration": 5025959,
            "prompt_eval_count": 26,
            "prompt_eval_duration": 325953000,
            "eval_count": 290,
            "eval_duration": 4709213000
        }

        */

        // parse response string to JSon object
        nlohmann::json httpResponseJSon;
        try {
            httpResponseJSon = nlohmann::json::parse(command.httpResponse);
        } catch (...) {
            // catch ALL exceptions
            MF_DEBUG(
                "Error: unable to parse ollama JSon response:" << endl <<
                "'" << command.httpResponse << "'" << endl
            );

            command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
            command.errorMessage = "Error: unable to parse ollama JSon response: '" + command.httpResponse + "'";
            command.answerMarkdown.clear();
            command.answerTokens = 0;
            command.answerLlmModel = llmModel;

            return;
        }

        MF_DEBUG(
            "OllamaWingman::curlPost() parsed response:" << endl
            << ">>>"
            << httpResponseJSon.dump(4)
            << "<<<"
            << endl);

        MF_DEBUG("OllamaWingman::curlPost() fields:" << endl);
        if(httpResponseJSon.contains("model")) {
            httpResponseJSon["model"].get_to(command.answerLlmModel);
            MF_DEBUG("  model: " << command.answerLlmModel << endl);
        }
        if(httpResponseJSon.contains("response")) {
            httpResponseJSon["response"].get_to(command.answerMarkdown);
            // TODO ask LLM for HTML formatted response
            if(!command.isStructured()) {
                m8r::replaceAll(
                    "\n",
                    "<br/>",
                    command.answerMarkdown);
            }
            MF_DEBUG("  response (HTML): " << command.answerMarkdown << endl);
        } else {
            command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
            command.errorMessage.assign(
                "No response in the ollama API HTTP response");
            command.answerMarkdown.clear();
            command.answerTokens = 0;
            command.answerLlmModel = llmModel;
        }
        if(httpResponseJSon.contains("prompt_eval_count")) {
            httpResponseJSon["prompt_eval_count"].get_to(command.promptTokens);
            MF_DEBUG("  prompt_eval_count: " << command.promptTokens << endl);
        }
        if(httpResponseJSon.contains("eval_count")) {
            httpResponseJSon["eval_count"].get_to(command.answerTokens);
            MF_DEBUG("  eval_count: " << command.answerTokens << endl);
        }
#if !defined(__APPLE__) && !defined(_WIN32)
    }
    else {
        command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        command.errorMessage.assign(
            "ollama API HTTP request to chat failed: unable to initialize cURL");
    }
#endif
}

void OllamaWingman::embeddingsHttpPost(CommandWingmanEmbeddings& command) {
    // empty prompt - empty vector
    if(command.prompt.empty()) {
        command.httpResponse.clear();
        command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
        command.errorMessage.clear();
        command.answerLlmModel = llmModel;
        command.answerEmbeddings.clear();

        return;
    }

#if !defined(__APPLE__) && !defined(_WIN32)
    CURL* curl = curl_easy_init();
    if (curl) {
#endif
        // TODO: remove escape if not needed
        //string escapedPrompt{command.prompt};
        //replaceAll("\n", " ", escapedPrompt);
        //replaceAll("\"", "\\\"", escapedPrompt);

        /*
        ollama API JSon request example:

        curl -X POST http://localhost:11434/api/embeddings -d '{
            "model": "llama2",
            "prompt":"Why is the sky blue?",
        }'

        */
        nlohmann::json requestJSon;
        requestJSon["model"] = llmModel;
        requestJSon["prompt"] = command.prompt;

        string requestJSonStr = requestJSon.dump(
            4, ' ', false, nlohmann::json::error_handler_t::replace);

        string url =
            this->url +
            (stringEndsWith(this->url, "/")?"":"/") +
            "api/embeddings";

        MF_DEBUG(
            "OllamaWingman::curlPost() promptJSon: '" << url << "'" << endl
            << ">>>"
            << requestJSonStr
            << "<<<"
            << endl);

#if defined(_WIN32) || defined(__APPLE__)
        QNetworkAccessManager networkManager;

        QNetworkRequest request(QUrl(QString::fromStdString(url)));
        request.setHeader(
            QNetworkRequest::ContentTypeHeader,
            "application/json");

        QNetworkReply* reply = networkManager.post(
            request,
            requestJSonStr.c_str()
        );
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();

        command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK;

        // response: error handling
        auto error = reply->error();
        if(error != QNetworkReply::NoError) {
            command.errorMessage =
                "Error: request to ollama Wingman provider failed due a network error - " +
                reply->errorString().toStdString();
            MF_DEBUG(command.errorMessage << endl);
            command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        }
        QByteArray read;
        if(command.status == m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_OK) {
            read = reply->readAll();

            if(read.isEmpty()) {
                command.errorMessage =
                    "Error: Request to ollama Wingman provider failed - response is empty'";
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
                "Successful ollama Wingman provider response:" << endl <<
                "  '" << command.httpResponse << "'" << endl);
        }
        reply->deleteLater();
#else
        // set up cURL options: POST
        command.httpResponse.clear();
        curl_easy_setopt(
            curl, CURLOPT_URL,
            url.c_str());
        curl_easy_setopt(
            curl, CURLOPT_POSTFIELDS,
            requestJSonStr.c_str());
        curl_easy_setopt(
            curl, CURLOPT_WRITEFUNCTION,
            ollamaCurlWriteCallback);
        curl_easy_setopt(
            curl, CURLOPT_WRITEDATA,
            &command.httpResponse);

        // perform POST request
        CURLcode res = curl_easy_perform(curl);

        // clean up
        curl_easy_cleanup(curl);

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
            "Error: Wingman ollama cURL/QtNetwork request to get embeddings "
            "failed (error message/HTTP response):" << endl <<
            "  '" << command.errorMessage << "'" << endl <<
            "  '" << command.httpResponse << "'" << endl;

            command.answerLlmModel = llmModel;
            command.answerEmbeddings.clear();

            return;
        }

        // parse JSon
        /*
        ollama API JSon response example:

        {
            "embedding": [
                0.8623529076576233,
                ...
                0.8623529076576233
            ]
        }

        */

        // parse response string to JSon object
        nlohmann::json httpResponseJSon;
        try {
            httpResponseJSon = nlohmann::json::parse(command.httpResponse);
        } catch (...) {
            // catch ALL exceptions
            MF_DEBUG(
                "Error: unable to parse ollama JSon response:" << endl <<
                "'" << command.httpResponse << "'" << endl
            );

            command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
            command.errorMessage = "Error: unable to parse ollama JSon response: '" + command.httpResponse + "'";
            command.answerLlmModel = llmModel;
            command.answerEmbeddings.clear();

            return;
        }

        /*
        MF_DEBUG(
            "OllamaWingman::curlPost() parsed response:" << endl
            << ">>>"
            << httpResponseJSon.dump(4)
            << "<<<"
            << endl);
        */

        // MF_DEBUG("OllamaWingman::curlPost() fields:" << endl);
        if(httpResponseJSon.contains("embedding")) {
            for(const auto& item : httpResponseJSon["embedding"].items()) {
                // MF_DEBUG("  item #" << item.key() << ": " << item.value() << endl);
                command.answerEmbeddings.push_back(item.value());
            }
            // MF_DEBUG("  EMBEDDINGS vector: " << command.answerEmbeddings.size() << endl);
        }
#ifdef MF_DEBUG
        else {
            MF_DEBUG("  EMBEDDINGS: 'embedding' key not found in" << endl);
        }
#endif

#if !defined(__APPLE__) && !defined(_WIN32)
    }
    else {
        command.status = m8r::WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
        command.errorMessage.assign(
            "ollama API HTTP request to get embeddings failed: unable to initialize cURL");
    }
#endif
}

std::vector<std::string>& OllamaWingman::listModels()
{
    listModelsHttpGet();

    return this->llmModels;
}

void OllamaWingman::chat(CommandWingmanChat& command) {
    chatHttpPost(command);
}

void OllamaWingman::embeddings(CommandWingmanEmbeddings& command) {
    embeddingsHttpPost(command);
}

} // m8r namespace
