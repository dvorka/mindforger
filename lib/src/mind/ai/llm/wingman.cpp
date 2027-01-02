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

#include <iostream>

#include "../../../gear/http_utils.h"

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

bool Wingman::postJson(
    const string& url,
    const vector<string>& headers,
    const string& json,
    CommandWingmanChat& command) const
{
    HttpRequest request{};
    request.url = url;
    request.headers = headers;
    request.headers.push_back("Content-Type: application/json");
    request.body = json;
    request.isErrorBodyWanted = true;
    MF_DEBUG("Wingman request to " << url << ":" << endl << json << endl);

    HttpResponse response = httpRequest(request, command.stop.get());
    if(response.error.empty() && response.body.empty()) {
        response.error = "the response is empty";
    }
    command.httpResponse = response.body;
    if(!response.error.empty()) {
        cerr << "Error: Wingman request failed: " << response.error << endl;
        fail(command, response.error);
        return false;
    }
    MF_DEBUG("Wingman response:" << endl << command.httpResponse << endl);
    command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_OK;
    command.errorMessage.clear();
    return true;
}

void Wingman::fail(CommandWingmanChat& command, const string& error) const
{
    command.status = WingmanStatusCode::WINGMAN_STATUS_CODE_ERROR;
    command.errorMessage = error;
    command.answerMarkdown.clear();
    command.answerTokens = 0;
    command.answerLlmModel = llmModel;
}

} // m8r namespace
