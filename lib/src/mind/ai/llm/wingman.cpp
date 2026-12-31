/*
 wingman.cpp     MindForger thinking notebook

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
#include "wingman.h"

#if !defined(__APPLE__) && !defined(_WIN32)
  #include <curl/curl.h>
#endif

namespace m8r {

using namespace std;

/*
 * Wingman class implementation.
 */

Wingman::Wingman(WingmanLlmProviders llmProvider)
    : llmModel{}
{
    this->llmProvider = llmProvider;
}

Wingman::~Wingman()
{
}

#if !defined(__APPLE__) && !defined(_WIN32)
namespace {

// called by cURL at least once per second, non-zero aborts the request
int stopCallback(void* command, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return static_cast<const CommandWingmanChat*>(command)->isStopped() ? 1 : 0;
}

} // anonymous namespace

void Wingman::makeStoppable(void* curl, CommandWingmanChat& command)
{
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stopCallback);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &command);
}
#endif

} // m8r namespace
