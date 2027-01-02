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

#include "../../../gear/http_utils.h"
#include "../../../gear/string_utils.h"

namespace m8r {

using namespace std;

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

string OllamaWingman::endpoint(const string& name) const
{
    return url + (stringEndsWith(url, "/") ? "" : "/") + "api/" + name;
}

vector<string>& OllamaWingman::listModels()
{
    llmModels.clear();
    lastListModelsSucceeded = false;
    HttpRequest request{};
    request.url = endpoint("tags");
    request.timeoutSeconds = LIST_MODELS_TIMEOUT_SECONDS;
    const HttpResponse response = httpRequest(request, nullptr);
    if(!response.error.empty()) {
        MF_DEBUG("ollama models error: " << response.error << endl);
        return llmModels;
    }
    // not an exception: it is called also outside of Mind::wingmanChat()
    const nlohmann::json answer =
        nlohmann::json::parse(response.body, nullptr, false);
    // the server w/o any model is fine too
    if(!answer.contains("models")) return llmModels;
    lastListModelsSucceeded = true;
    for(const nlohmann::json& model:answer["models"]) {
        if(model.contains("name") && model["name"].is_string()) {
            llmModels.push_back(model["name"].get<string>());
        }
    }
    return llmModels;
}

/*
Response:
{
    "model": "llama2",
    "response": "The sky is blue because it is the color of the sky.",
    "done": true,
    "prompt_eval_count": 26,
    "eval_count": 290
}

See https://github.com/ollama/ollama/blob/main/docs/api.md#generate-a-completion
*/
void OllamaWingman::chat(CommandWingmanChat& command)
{
    nlohmann::json request{};
    request["model"] = llmModel;
    request["stream"] = false;
    if(!command.system.empty()) {
        request["system"] = command.system;
    }
    if(command.isStructured()) {
        request["prompt"] = command.prompt;
        // constrained decoding: the answer is valid JSON of the schema
        // (deterministic, no reasoning trace)
        request["format"] = nlohmann::json::parse(command.formatSchema);
        request["think"] = false;
        request["options"] = {{"temperature", 0}};
        const int contextSize =
            contextSizeFor(command.system.size() + command.prompt.size());
        if(contextSize) {
            request["options"]["num_ctx"] = contextSize;
        }
    } else {
        string escapedPrompt{command.prompt};
        replaceAll("\n", " ", escapedPrompt);
        replaceAll("\"", "\\\"", escapedPrompt);
        request["prompt"] = escapedPrompt;
    }
    if(!postJson(
        endpoint("generate"), {},
        request.dump(4, ' ', false, nlohmann::json::error_handler_t::replace), command))
    {
        return;
    }

    const nlohmann::json answer = nlohmann::json::parse(command.httpResponse);
    if(!answer.contains("response")) {
        // e.g. the model is not installed
        fail(
            command,
            answer.contains("error") && answer["error"].is_string()
                ? answer["error"].get<string>()
                : "no response in the answer of ollama");
        return;
    }
    command.answerMarkdown = answer["response"].get<string>();
    if(!command.isStructured()) {
        replaceAll("\n", "<br/>", command.answerMarkdown);
    }
    // the rest is for information only: it must not spoil the answer
    if(answer.contains("model") && answer["model"].is_string()) {
        command.answerLlmModel = answer["model"].get<string>();
    }
    if(answer.contains("prompt_eval_count")
       && answer["prompt_eval_count"].is_number())
    {
        command.promptTokens = answer["prompt_eval_count"].get<int>();
    }
    if(answer.contains("eval_count") && answer["eval_count"].is_number()) {
        command.answerTokens = answer["eval_count"].get<int>();
    }
}

void OllamaWingman::embeddings(CommandWingmanEmbeddings& command)
{
    command.httpResponse.clear();
    command.errorMessage.clear();
    command.answerEmbeddings.clear();
    command.answerLlmModel = llmModel;
    command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
    // empty prompt - empty vector
    if(command.prompt.empty()) {
        return;
    }

    nlohmann::json json{};
    json["model"] = llmModel;
    json["prompt"] = command.prompt;
    HttpRequest request{};
    request.url = endpoint("embeddings");
    request.headers.push_back("Content-Type: application/json");
    request.body = json.dump(4, ' ', false, nlohmann::json::error_handler_t::replace);
    request.isErrorBodyWanted = true;
    const HttpResponse response = httpRequest(request, nullptr);
    command.httpResponse = response.body;
    command.errorMessage = response.error;
    if(response.error.empty()) {
        const nlohmann::json answer =
            nlohmann::json::parse(response.body, nullptr, false);
        if(answer.contains("embedding") && answer["embedding"].is_array()) {
            for(const nlohmann::json& number:answer["embedding"]) {
                if(!number.is_number()) continue;
                command.answerEmbeddings.push_back(number.get<float>());
            }
            return;
        }
        command.errorMessage = "no embedding in the answer of ollama";
    }
    command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
}

} // m8r namespace
