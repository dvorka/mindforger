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
constexpr const char* TOO_BIG = "the response is too big";

#if !defined(_WIN32) && !defined(__APPLE__)
// returned number which differs from the size aborts the request
size_t writeCallback(void* contents, size_t size, size_t count, void* body)
{
    string* text = static_cast<string*>(body);
    if(text->size() + size * count > HTTP_MAX_RESPONSE_BYTES) return 0;
    text->append(static_cast<char*>(contents), size * count);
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

HttpResponse httpRequest(const HttpRequest& request, const atomic<bool>* stop)
{
    HttpResponse response{};
    QNetworkAccessManager manager;
    QNetworkRequest qRequest(
        QUrl::fromEncoded(QByteArray::fromStdString(request.url)));
    for(const string& header:request.headers) {
        const QByteArray line = QByteArray::fromStdString(header);
        const int colon = static_cast<int>(line.indexOf(':'));
        qRequest.setRawHeader(line.left(colon), line.mid(colon + 1).trimmed());
    }
    QNetworkReply* reply = request.body.empty()
        ? manager.get(qRequest)
        : manager.post(qRequest, QByteArray::fromStdString(request.body));

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    bool isAborted{false}, isTooBig{false};
    QObject::connect(reply, &QNetworkReply::readyRead, reply, [&]() {
        if(reply->bytesAvailable() > static_cast<qint64>(HTTP_MAX_RESPONSE_BYTES)) {
            isAborted = isTooBig = true;
            reply->abort();
        }
    });
    QElapsedTimer elapsed;
    elapsed.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, reply, [&]() {
        const bool isLate =
            request.timeoutSeconds && elapsed.elapsed() > request.timeoutSeconds*1000;
        if(isLate || (stop && *stop)) {
            isAborted = true;
            reply->abort();
        }
    });
    timer.start(250);
    loop.exec();
    timer.stop();

    const bool isHttpError = !isAborted && reply->error() != QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 400;
    if(reply->error() == QNetworkReply::NoError
       || (isHttpError && request.isErrorBodyWanted && reply->bytesAvailable()))
    {
        response.body = reply->readAll().toStdString();
    } else {
        response.error = isTooBig ? TOO_BIG : reply->errorString().toStdString();
    }
    reply->deleteLater();
    return response;
}

#else

HttpResponse httpRequest(const HttpRequest& request, const atomic<bool>* stop)
{
    HttpResponse response{};
    CURL* curl = curl_easy_init();
    if(!curl) {
        response.error = "unable to initialize the HTTP client";
        return response;
    }
    curl_slist* headers{nullptr};
    for(const string& header:request.headers) {
        headers = curl_slist_append(headers, header.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_URL, request.url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    if(!request.body.empty()) {
        curl_easy_setopt(
            curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(request.body.size()));
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.body.c_str());
    }
    curl_easy_setopt(
        curl, CURLOPT_TIMEOUT, static_cast<long>(request.timeoutSeconds));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, request.isErrorBodyWanted ? 0L : 1L);
    // any compression which is supported
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    if(stop) {
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stopCallback);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, stop);
    }
    const CURLcode code = curl_easy_perform(curl);
    if(code != CURLE_OK) {
        response.body.clear();
        response.error =
            code == CURLE_WRITE_ERROR ? TOO_BIG : curl_easy_strerror(code);
    }
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    return response;
}

#endif

HttpResponse httpGet(const string& url, const atomic<bool>& stop)
{
    HttpRequest request{};
    request.url = url;
    request.headers.push_back(string{"User-Agent: "} + USER_AGENT);
    request.timeoutSeconds = TIMEOUT_SECONDS;
    return httpRequest(request, &stop);
}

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
