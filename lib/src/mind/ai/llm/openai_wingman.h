/*
 openai_wingman.h     MindForger thinking notebook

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
#ifndef M8R_OPENAI_WINGMAN_H
#define M8R_OPENAI_WINGMAN_H

#include "openai_compatible_wingman.h"

namespace m8r {

/**
 * @brief OpenAI Wingman.
 */
class OpenAiWingman : public OpenAiCompatibleWingman
{
public:
    explicit OpenAiWingman(const std::string& apiKey);
    OpenAiWingman(const OpenAiWingman&) = delete;
    OpenAiWingman(const OpenAiWingman&&) = delete;
    OpenAiWingman& operator=(const OpenAiWingman&) = delete;
    OpenAiWingman& operator=(const OpenAiWingman&&) = delete;
    ~OpenAiWingman() override = default;

protected:
    bool isChatModel(const std::string& llmModel) const override
    {
        return llmModel.find("gpt") != std::string::npos;
    }
};

}
#endif // M8R_OPENAI_WINGMAN_H
