#include "net/http_client.hpp"

#include "util/totk_log.hpp"

#include <cstdio>
#include <exception>

#include <curl/curl.h>
#include <switch.h>

namespace totk::net {

namespace {

bool gInitialized = false;

size_t writeCallback(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* body = static_cast<std::vector<uint8_t>*>(userdata);
    const size_t bytes = size * nmemb;
    body->insert(body->end(), ptr, ptr + bytes);
    return bytes;
}

CURL* makeEasyHandle(const std::string& url, std::vector<uint8_t>* body) {
    CURL* curl = curl_easy_init();
    if (!curl) return nullptr;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, body);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");  // compressed when offered; pages are about 9x smaller
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "totk-save-editor/1.0 (+homebrew)");
    // Mozilla's root certificates, bundled with the app.
    curl_easy_setopt(curl, CURLOPT_CAINFO, "romfs:/data/cacert.pem");
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    return curl;
}

struct MemoryDownload {
    CURL* curl = nullptr;
    std::vector<uint8_t>* body = nullptr;  // room for `limit` bytes is already reserved
    uint64_t start = 0;                    // already received when this try began
    uint64_t limit = 0;
    const std::function<bool(uint64_t)>* onProgress = nullptr;
};

size_t memoryCallback(char* data, size_t size, size_t count, void* user) {
    auto* download = static_cast<MemoryDownload*>(user);
    if (download->start > 0) {
        long status = 0;
        curl_easy_getinfo(download->curl, CURLINFO_RESPONSE_CODE, &status);
        if (status == 200) {
            // The server ignored the request to continue and sent the whole file.
            download->body->clear();
            download->start = 0;
        }
    }
    const size_t bytes = size * count;
    if (bytes > download->limit - download->body->size()) return 0;  // longer than it should be
    download->body->insert(download->body->end(), data, data + bytes);
    return bytes;
}

int downloadProgress(void* user, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const auto* download = static_cast<MemoryDownload*>(user);
    return (*download->onProgress)(download->body->size()) ? 0 : 1;
}

}  // namespace

void HttpClient::initialize() {
    if (gInitialized) return;

    // userAppInit() in switch_wrapper.c has already started the sockets.
    curl_global_init(CURL_GLOBAL_DEFAULT);
    gInitialized = true;
}

void HttpClient::shutdown() {
    if (!gInitialized) return;
    curl_global_cleanup();
    gInitialized = false;
}

HttpResponse HttpClient::get(const std::string& url) {
    HttpResponse response;
    if (!gInitialized) {
        response.error = "Networking not initialized.";
        return response;
    }

    CURL* curl = makeEasyHandle(url, &response.body);
    if (!curl) {
        response.error = "curl_easy_init failed.";
        return response;
    }

    const CURLcode result = curl_easy_perform(curl);
    if (result != CURLE_OK) {
        response.error = curl_easy_strerror(result);
        curl_easy_cleanup(curl);
        return response;
    }

    long statusCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &statusCode);
    curl_easy_cleanup(curl);

    response.statusCode = statusCode;
    response.success = statusCode >= 200 && statusCode < 300;
    if (!response.success) {
        response.error = "HTTP " + std::to_string(statusCode);
    }
    return response;
}

std::vector<HttpResponse> HttpClient::getMany(const std::vector<std::string>& urls) {
    std::vector<HttpResponse> responses(urls.size());
    if (!gInitialized || urls.empty()) {
        for (auto& r : responses) r.error = "Networking not initialized.";
        return responses;
    }

    CURLM* multi = curl_multi_init();
    if (!multi) {
        for (auto& r : responses) r.error = "curl_multi_init failed.";
        return responses;
    }

    // Every connection needs memory, and the console has little to spare.
    constexpr long kMaxConcurrent = 6;
    curl_multi_setopt(multi, CURLMOPT_MAX_TOTAL_CONNECTIONS, kMaxConcurrent);

    std::vector<CURL*> handles(urls.size(), nullptr);
    for (size_t i = 0; i < urls.size(); ++i) {
        if (urls[i].empty()) {
            responses[i].error = "Empty URL.";
            continue;
        }
        handles[i] = makeEasyHandle(urls[i], &responses[i].body);
        if (handles[i]) {
            curl_multi_add_handle(multi, handles[i]);
        } else {
            responses[i].error = "curl_easy_init failed.";
        }
    }

    int stillRunning = 0;
    curl_multi_perform(multi, &stillRunning);
    while (stillRunning > 0) {
        int numfds = 0;
        curl_multi_wait(multi, nullptr, 0, 1000, &numfds);
        curl_multi_perform(multi, &stillRunning);
    }

    int messagesLeft = 0;
    CURLMsg* msg = nullptr;
    while ((msg = curl_multi_info_read(multi, &messagesLeft)) != nullptr) {
        if (msg->msg != CURLMSG_DONE) continue;
        CURL* handle = msg->easy_handle;
        size_t index = handles.size();
        for (size_t i = 0; i < handles.size(); ++i) {
            if (handles[i] == handle) {
                index = i;
                break;
            }
        }
        if (index == handles.size()) continue;

        HttpResponse& response = responses[index];
        if (msg->data.result != CURLE_OK) {
            response.error = curl_easy_strerror(msg->data.result);
            continue;
        }
        long statusCode = 0;
        curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &statusCode);
        response.statusCode = statusCode;
        response.success = statusCode >= 200 && statusCode < 300;
        if (!response.success) response.error = "HTTP " + std::to_string(statusCode);
    }

    for (CURL* handle : handles) {
        if (!handle) continue;
        curl_multi_remove_handle(multi, handle);
        curl_easy_cleanup(handle);
    }
    curl_multi_cleanup(multi);

    return responses;
}

bool HttpClient::download(const std::string& url, const std::string& path, uint64_t expectedSize,
                          const std::function<bool(uint64_t)>& onProgress, std::string& error) {
    if (!gInitialized) {
        error = "networking not initialized";
        return false;
    }
    std::vector<uint8_t> body;
    try {
        body.reserve(expectedSize);
    } catch (const std::exception&) {
        error = "not enough memory";
        return false;
    }

    bool complete = false;
    for (int triesWithoutProgress = 0; !complete;) {
        const size_t before = body.size();
        CURL* curl = makeEasyHandle(url, nullptr);
        if (!curl) {
            error = "curl_easy_init failed";
            return false;
        }
        MemoryDownload download{curl, &body, before, expectedSize, &onProgress};
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, memoryCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &download);
        curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, nullptr);  // byte positions must match the file
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTPS);
        curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, CURLPROTO_HTTPS);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 0L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1024L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 20L);
        curl_easy_setopt(curl, CURLOPT_RESUME_FROM_LARGE, static_cast<curl_off_t>(before));
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, downloadProgress);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &download);
        const CURLcode result = curl_easy_perform(curl);
        curl_easy_cleanup(curl);

        complete = result == CURLE_OK && body.size() == expectedSize;
        if (complete) break;
        const bool wrongSize = result == CURLE_OK || result == CURLE_WRITE_ERROR;
        error = wrongSize ? "the file had the wrong size" : curl_easy_strerror(result);
        TOTK_LOG("download: stopped at %zu of %llu bytes: %s", body.size(),
                 static_cast<unsigned long long>(expectedSize), error.c_str());
        if (wrongSize || result == CURLE_HTTP_RETURNED_ERROR || !onProgress(body.size())) return false;
        triesWithoutProgress = body.size() > before ? 0 : triesWithoutProgress + 1;
        if (triesWithoutProgress == 5) return false;
        if (result == CURLE_RANGE_ERROR) body.clear();  // this server can't continue a download
        for (int i = 0; i < 20 && onProgress(body.size()); ++i) svcSleepThread(100'000'000);
    }

    // In one write, because the SD card is slow at growing a file bit by bit.
    FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) {
        error = "could not write to the SD card";
        return false;
    }
    const bool written = std::fwrite(body.data(), 1, body.size(), file) == body.size();
    const bool closed = std::fclose(file) == 0;
    if (!written || !closed) {
        std::remove(path.c_str());
        error = "could not write to the SD card";
        return false;
    }
    error.clear();
    return true;
}

}  // namespace totk::net
