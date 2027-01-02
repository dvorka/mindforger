/*
 openai_wingman.cpp     MindForger thinking notebook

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
#include "openai_wingman.h"

namespace m8r {

using namespace std;

OpenAiWingman::OpenAiWingman(const string& apiKey)
    : OpenAiCompatibleWingman(
          WingmanLlmProviders::WINGMAN_PROVIDER_OPENAI,
          "https://api.openai.com/v1",
          apiKey,
          {"gpt-3.5-turbo", "gpt-4"})
{
}

} // m8r namespace
