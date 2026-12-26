#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace totk::net {

struct HttpResponse {
    bool success = false;
    long statusCode = 0;
    std::vector<uint8_t> body;
    std::string error;
};

// Network requests through libcurl. Every call blocks, so run them with brls::async and return to
// the UI with brls::sync.
class HttpClient {
public:
    // Call once at startup, before any request.
    static void initialize();
    static void shutdown();

    static HttpResponse get(const std::string& url);

    // Downloads a large file into memory, then writes it to `path` in one go
    // (replacing it). There is no overall time limit: a slow connection may
    // take minutes. A dropped or stalled one is continued where it stopped, until
    // several tries in a row add nothing. HTTPS only. onProgress gets the
    // bytes so far and returns false to cancel.
    static bool download(const std::string& url, const std::string& path, uint64_t expectedSize,
                         const std::function<bool(uint64_t)>& onProgress, std::string& error);

    // Fetches several URLs at the same time and returns the results in the same order. Empty strings
    // are skipped, and their result stays unsuccessful.
    static std::vector<HttpResponse> getMany(const std::vector<std::string>& urls);
};

}  // namespace totk::net
