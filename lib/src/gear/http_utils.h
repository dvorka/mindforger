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

namespace m8r {

struct HttpResponse
{
    std::string body{};
    // empty if the request succeeded
    std::string error{};
};

/**
 * @brief HTTP GET - blocks the calling thread until the response is read, the request
 * is stopped (from any thread), or it times out.
 */
HttpResponse httpGet(const std::string& url, const std::atomic<bool>& stop);

/**
 * @brief Percent-encode a value of the URL query.
 */
std::string urlEncode(const std::string& text);

}
#endif // M8R_HTTP_UTILS_H
