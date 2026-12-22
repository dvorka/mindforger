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
#include <string>

#include <gtest/gtest.h>

#include "../../../src/mind/ai/llm/openai_wingman.h"
#include "../../../src/mind/ai/llm/openrouter_wingman.h"
#include "../../../src/mind/ai/llm/ollama_wingman.h"

using namespace std;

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
