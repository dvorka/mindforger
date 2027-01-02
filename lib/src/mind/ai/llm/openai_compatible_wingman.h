/*
 openai_compatible_wingman.h     MindForger thinking notebook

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
#ifndef M8R_OPENAI_COMPATIBLE_WINGMAN_H
#define M8R_OPENAI_COMPATIBLE_WINGMAN_H

#include <stdexcept>
#include <string>

#include "wingman.h"

namespace m8r {

/**
 * @brief Wingman which talks to any provider w/ the API of OpenAI (chat completions).
 *
 * @see https://platform.openai.com/docs/api-reference/chat
 */
class OpenAiCompatibleWingman : public Wingman
{
private:
    // e.g. https://api.openai.com/v1
    std::string apiUrl;
    std::string apiKey;
    // models offered if the provider does not say which ones it has
    std::vector<std::string> defaultLlmModels;
    std::vector<std::string> llmModels;
    bool lastListModelsSucceeded;

public:
    /**
     * @brief Chat request: system prompt, prompt of the user and structured output.
     */
    static std::string chatRequest(
        const std::string& llmModel, const CommandWingmanChat& command);

    explicit OpenAiCompatibleWingman(
        WingmanLlmProviders provider,
        const std::string& apiUrl,
        const std::string& apiKey,
        const std::vector<std::string>& defaultLlmModels);
    OpenAiCompatibleWingman(const OpenAiCompatibleWingman&) = delete;
    OpenAiCompatibleWingman(const OpenAiCompatibleWingman&&) = delete;
    OpenAiCompatibleWingman& operator=(const OpenAiCompatibleWingman&) = delete;
    OpenAiCompatibleWingman& operator=(const OpenAiCompatibleWingman&&) = delete;
    ~OpenAiCompatibleWingman() override = default;

    /**
     * @brief List (and cache) LLM model names.
     */
    std::vector<std::string>& listModels() override;

    /**
     * @brief LLM model names cached by the last listModels() call w/o contacting the
     * API (empty if listModels() was not called).
     */
    const std::vector<std::string>& getModels() const { return llmModels; }

    /**
     * @brief Did the last listModels() call get models from the provider, or were the
     * default ones used?
     */
    bool didLastListModelsSucceed() const { return lastListModelsSucceeded; }

    void chat(CommandWingmanChat& command) override;

    void embeddings(CommandWingmanEmbeddings& command) override
    {
        UNUSED_ARG(command);
        throw std::runtime_error("this Wingman does not support embeddings");
    }

protected:
    /**
     * @brief Can the model be used by Wingman? Providers have also models for images,
     * sound, ...
     */
    virtual bool isChatModel(const std::string& llmModel) const
    {
        UNUSED_ARG(llmModel);
        return true;
    }

private:
    void readModels();
    std::string authorization() const { return "Authorization: Bearer " + apiKey; }
};

}
#endif // M8R_OPENAI_COMPATIBLE_WINGMAN_H
