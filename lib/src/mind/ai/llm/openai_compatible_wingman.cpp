/*
 openai_compatible_wingman.cpp     MindForger thinking notebook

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
#include "openai_compatible_wingman.h"

#include "../../../representations/json/nlohmann/json.hpp"

#include "../../../gear/http_utils.h"
#include "../../../gear/string_utils.h"

namespace m8r {

using namespace std;

OpenAiCompatibleWingman::OpenAiCompatibleWingman(
    WingmanLlmProviders provider,
    const string& apiUrl,
    const string& apiKey,
    const vector<string>& defaultLlmModels)
    : Wingman(provider),
      apiUrl{apiUrl},
      apiKey{apiKey},
      defaultLlmModels{defaultLlmModels},
      llmModels{},
      lastListModelsSucceeded{false}
{
    llmModel = defaultLlmModels.front();
}

vector<string>& OpenAiCompatibleWingman::listModels()
{
    llmModels.clear();
    lastListModelsSucceeded = false;
    readModels();
    if(llmModels.empty()) llmModels = defaultLlmModels;
    return llmModels;
}

void OpenAiCompatibleWingman::readModels()
{
    HttpRequest request{};
    request.url = apiUrl + "/models";
    request.headers.push_back(authorization());
    request.timeoutSeconds = LIST_MODELS_TIMEOUT_SECONDS;
    const HttpResponse response = httpRequest(request, nullptr);
    if(!response.error.empty()) {
        MF_DEBUG("Wingman models error: " << response.error << endl);
        return;
    }
    // not an exception: it is called also outside of Mind::wingmanChat()
    const nlohmann::json answer =
        nlohmann::json::parse(response.body, nullptr, false);
    // an error (e.g. bad API key) might be HTTP 200 w/o the data
    if(!answer.contains("data") || !answer["data"].is_array()) return;
    lastListModelsSucceeded = true;
    for(const nlohmann::json& model:answer["data"]) {
        if(!model.contains("id") || !model["id"].is_string()) continue;
        const string id = model["id"].get<string>();
        if(isChatModel(id)) llmModels.push_back(id);
    }
}

string OpenAiCompatibleWingman::chatRequest(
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

/*
Response:
{
    "model": "gpt-3.5-turbo-0613",
    "choices": [
        {
            "index": 0,
            "message": {"role": "assistant", "content": "...LLM answer..."},
            "finish_reason": "stop"
        }
    ],
    "usage": {"prompt_tokens": 26, "completion_tokens": 491, "total_tokens": 517}
}
*/
void OpenAiCompatibleWingman::chat(CommandWingmanChat& command)
{
    if(!postJson(
        apiUrl + "/chat/completions", {authorization()},
        chatRequest(llmModel, command), command))
    {
        return;
    }

    const nlohmann::json answer = nlohmann::json::parse(command.httpResponse);
    if(!answer.contains("choices") || answer["choices"].empty()) {
        const bool isExplained = answer.contains("error")
            && answer["error"].contains("message")
            && answer["error"]["message"].is_string();
        fail(
            command,
            isExplained ? answer["error"]["message"].get<string>()
                        : "no choices in the response of the LLM provider");
        return;
    }

    const nlohmann::json& choice = answer["choices"].at(0);
    // cut answers are useless; there might be null, if the provider does not know
    if(choice.contains("finish_reason") && choice["finish_reason"].is_string()
       && choice["finish_reason"] != "stop")
    {
        fail(
            command,
            "the answer is not complete, finish_reason: "
                + choice["finish_reason"].get<string>());
        return;
    }
    command.answerMarkdown = choice.at("message").at("content").get<string>();
    if(!command.isStructured()) {
        replaceAll("\n", "<br/>", command.answerMarkdown);
    }
    // the rest is for information only: it must not spoil the answer
    if(answer.contains("model") && answer["model"].is_string()) {
        command.answerLlmModel = answer["model"].get<string>();
    }
    const nlohmann::json usage = answer.value("usage", nlohmann::json::object());
    if(usage.contains("prompt_tokens") && usage["prompt_tokens"].is_number()) {
        command.promptTokens = usage["prompt_tokens"].get<int>();
    }
    if(usage.contains("completion_tokens") && usage["completion_tokens"].is_number()) {
        command.answerTokens = usage["completion_tokens"].get<int>();
    }
}

} // m8r namespace
