/*
 openrouter_wingman.cpp     MindForger thinking notebook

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
#include "openrouter_wingman.h"

namespace m8r {

using namespace std;

OpenRouterWingman::OpenRouterWingman(const string& apiKey)
    : OpenAiCompatibleWingman(
          WingmanLlmProviders::WINGMAN_PROVIDER_OPENROUTER,
          DEFAULT_OPENROUTER_API_URL,
          apiKey,
          {"openai/gpt-3.5-turbo", "openai/gpt-4", "anthropic/claude-3-haiku",
           "anthropic/claude-3-sonnet"})
{
}

} // m8r namespace
