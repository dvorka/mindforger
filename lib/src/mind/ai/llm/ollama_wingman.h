/*
 ollama_wingman.h     MindForger thinking notebook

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
#ifndef M8R_OLLAMA_WINGMAN_H
#define M8R_OLLAMA_WINGMAN_H

#include <string>

#include "wingman.h"

namespace m8r {

/**
 * ollama Wingman implementation.
 *
 * @see: https://ollama.com
 * @see: https://ollama.com/library/llama2
 * @see: https://ollama.com/library/mistral
 */
class OllamaWingman : public Wingman
{
private:
    std::string url;
    std::vector<std::string> llmModels;
    bool lastListModelsSucceeded;

    std::string endpoint(const std::string& name) const;

public:
    /**
     * @brief Context (tokens) to be requested for the prompt, 0 if the default is
     * sufficient.
     */
    static int contextSizeFor(size_t promptBytes);

    explicit OllamaWingman(const std::string& url);
    OllamaWingman(const OllamaWingman&) = delete;
    OllamaWingman(const OllamaWingman&&) = delete;
    OllamaWingman& operator =(const OllamaWingman&) = delete;
    OllamaWingman& operator =(const OllamaWingman&&) = delete;
    ~OllamaWingman() override = default;

    virtual std::vector<std::string>& listModels() override;

    bool didLastListModelsSucceed() const { return lastListModelsSucceeded; }

    virtual void chat(CommandWingmanChat& command) override;
    virtual void embeddings(CommandWingmanEmbeddings& command) override;
};

}
#endif // M8R_OLLAMA_WINGMAN_H
