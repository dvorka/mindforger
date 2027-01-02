/*
 http_utils.h     MindForger thinking notebook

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
#ifndef M8R_HTTP_UTILS_H
#define M8R_HTTP_UTILS_H

#include <atomic>
#include <string>
#include <vector>

namespace m8r {

struct HttpRequest
{
    std::string url;
    // "Name: value"
    std::vector<std::string> headers{};
    // the request is POST if it has a body, GET otherwise
    std::string body{};
    // 0 is no limit: LLM might think for minutes
    int timeoutSeconds{0};
    // body of an error (HTTP 4xx, 5xx) says what is wrong: it is returned as any other
    bool isErrorBodyWanted{false};
};

struct HttpResponse
{
    std::string body{};
    // empty if the request succeeded
    std::string error{};
};

// a wrong server must not use all the memory
constexpr size_t HTTP_MAX_RESPONSE_BYTES = 16*1024*1024;

/**
 * @brief HTTP GET or POST - blocks the calling thread until the response is read, the
 * request is stopped (from any thread), it times out or the response is too big.
 *
 * @param stop might be nullptr
 */
HttpResponse httpRequest(const HttpRequest& request, const std::atomic<bool>* stop);

/**
 * @brief HTTP GET of a public service - blocks the calling thread until the response
 * is read, the request is stopped (from any thread), or it times out.
 */
HttpResponse httpGet(const std::string& url, const std::atomic<bool>& stop);

/**
 * @brief Percent-encode a value of the URL query.
 */
std::string urlEncode(const std::string& text);

}
#endif // M8R_HTTP_UTILS_H
