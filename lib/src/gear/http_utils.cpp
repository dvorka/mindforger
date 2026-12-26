/*
 http_utils.cpp     MindForger thinking notebook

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
#include "http_utils.h"

// HTTP client: CURL on Linux, Qt Network on macOS and Win
#if defined(_WIN32) || defined(__APPLE__)
  #include <QtNetwork>
#else
  #include <curl/curl.h>
#endif

#include "../app_info.h"

namespace m8r {

using namespace std;

namespace {

constexpr int TIMEOUT_SECONDS = 30;
// public services ask clients to say who they are, there is nothing about the user
constexpr const char* USER_AGENT =
    MINDFORGER_APP_NAME "/" MINDFORGER_VERSION_STRING " (" MINDFORGER_APP_URL ")";

#if !defined(_WIN32) && !defined(__APPLE__)
size_t writeCallback(void* contents, size_t size, size_t count, void* body)
{
    static_cast<string*>(body)->append(static_cast<char*>(contents), size * count);
    return size * count;
}

// called at least once per second, non-zero aborts the request
int stopCallback(void* stop, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return *static_cast<const atomic<bool>*>(stop) ? 1 : 0;
}
#endif

} // anonymous namespace

#if defined(_WIN32) || defined(__APPLE__)

HttpResponse httpGet(const string& url, const atomic<bool>& stop)
{
    HttpResponse response{};
    QNetworkAccessManager manager;
    QNetworkRequest request(QUrl::fromEncoded(QByteArray::fromStdString(url)));
    request.setHeader(QNetworkRequest::UserAgentHeader, USER_AGENT);
    QNetworkReply* reply = manager.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QElapsedTimer elapsed;
    elapsed.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, reply, [&stop, &elapsed, reply]() {
        if(stop || elapsed.elapsed() > TIMEOUT_SECONDS * 1000) reply->abort();
    });
    timer.start(250);
    loop.exec();
    timer.stop();
    if(reply->error() == QNetworkReply::NoError) {
        response.body = reply->readAll().toStdString();
    } else {
        response.error = reply->errorString().toStdString();
    }
    reply->deleteLater();
    return response;
}

#else

HttpResponse httpGet(const string& url, const atomic<bool>& stop)
{
    HttpResponse response{};
    CURL* curl = curl_easy_init();
    if(!curl) {
        response.error = "unable to initialize the HTTP client";
        return response;
    }
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, USER_AGENT);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(TIMEOUT_SECONDS));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    // any compression which is supported
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stopCallback);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &stop);
    const CURLcode code = curl_easy_perform(curl);
    if(code != CURLE_OK) {
        response.body.clear();
        response.error = curl_easy_strerror(code);
    }
    curl_easy_cleanup(curl);
    return response;
}

#endif

string urlEncode(const string& text)
{
    static const char* HEX = "0123456789ABCDEF";
    string encoded{};
    for(char c:text) {
        const auto u = static_cast<unsigned char>(c);
        const bool plain = (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z')
            || (u >= '0' && u <= '9') || u == '-' || u == '_' || u == '.' || u == '~';
        if(plain) {
            encoded += c;
        } else {
            encoded += '%';
            encoded += HEX[u >> 4];
            encoded += HEX[u & 15];
        }
    }
    return encoded;
}

}
