#include "net/hyruleworks_client.hpp"

#include "net/http_client.hpp"
#include "util/totk_log.hpp"

#include <cctype>

namespace totk::net {

namespace {

constexpr const char* kBaseUrl = "https://www.hyruleworks.com";
// The storage buckets behind these hosts refuse direct requests.
constexpr const char* kImageCdnHost = "https://d1r4ymb1he24h1.cloudfront.net";
constexpr const char* kBlueprintCdnHost = "https://d2fvvq21pbg82w.cloudfront.net";
constexpr const char* kImageBucketMarker = "hyruleworks.s3.us-east-2.amazonaws.com";
constexpr const char* kBlueprintBucketMarker = "hyruleworks-files.s3.us-east-2.amazonaws.com";

// The site puts its data in the page as escaped JSON inside a script, with every field written as
// \"key\":\"value\". Reading those directly is simpler than parsing the page.

// Returns the decoded value of a string field. Unknown escapes are kept as the plain letter.
bool extractStringField(const std::string& text, const std::string& key, size_t searchFrom, std::string& outValue,
                        size_t& outAfterPos) {
    const std::string token = "\\\"" + key + "\\\":\\\"";
    const size_t pos = text.find(token, searchFrom);
    if (pos == std::string::npos) return false;

    std::string value;
    size_t i = pos + token.size();
    while (i < text.size()) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const char next = text[i + 1];
            if (next == '"') {
                i += 2;
                outValue = value;
                outAfterPos = i;
                return true;
            }
            switch (next) {
                case 'n':
                    value.push_back('\n');
                    break;
                case 't':
                    value.push_back('\t');
                    break;
                case '\\':
                    value.push_back('\\');
                    break;
                case '/':
                    value.push_back('/');
                    break;
                default:
                    value.push_back(next);
                    break;
            }
            i += 2;
            continue;
        }
        value.push_back(text[i]);
        ++i;
    }
    return false;  // cut off before the closing quote
}

bool extractIntField(const std::string& text, const std::string& key, size_t searchFrom, int& outValue,
                     size_t& outAfterPos) {
    const std::string token = "\\\"" + key + "\\\":";
    const size_t pos = text.find(token, searchFrom);
    if (pos == std::string::npos) return false;

    size_t i = pos + token.size();
    bool negative = false;
    if (i < text.size() && text[i] == '-') {
        negative = true;
        ++i;
    }
    const size_t digitsStart = i;
    long value = 0;
    while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
        value = value * 10 + (text[i] - '0');
        ++i;
    }
    if (i == digitsStart) return false;

    outValue = static_cast<int>(negative ? -value : value);
    outAfterPos = i;
    return true;
}

// Reads a string array field. Its values must not contain a closing bracket.
bool extractStringArrayField(const std::string& text, const std::string& key, size_t searchFrom,
                             std::vector<std::string>& outValues, size_t& outAfterPos) {
    const std::string token = "\\\"" + key + "\\\":[";
    const size_t pos = text.find(token, searchFrom);
    if (pos == std::string::npos) return false;

    const size_t spanStart = pos + token.size();
    const size_t spanEnd = text.find(']', spanStart);
    if (spanEnd == std::string::npos) return false;

    size_t i = spanStart;
    while (i < spanEnd) {
        const size_t quoteStart = text.find("\\\"", i);
        if (quoteStart == std::string::npos || quoteStart >= spanEnd) break;
        const size_t quoteEnd = text.find("\\\"", quoteStart + 2);
        if (quoteEnd == std::string::npos || quoteEnd > spanEnd) break;
        outValues.push_back(text.substr(quoteStart + 2, quoteEnd - (quoteStart + 2)));
        i = quoteEnd + 2;
    }

    outAfterPos = spanEnd + 1;
    return true;
}

// How far to look for a card's fields, so a missing one isn't taken from the next card.
constexpr size_t kCardFieldWindow = 3000;

void parseCatalogCards(const std::string& text, std::vector<HyruleWorksBuildSummary>& outBuilds) {
    size_t searchPos = 0;
    while (true) {
        const size_t creatorTag = text.find("\\\"creator\\\":{", searchPos);
        if (creatorTag == std::string::npos) break;

        // A card's id comes right before its creator.
        const size_t lookbackStart = creatorTag > 64 ? creatorTag - 64 : 0;
        const size_t idKeyPos = text.rfind("\\\"id\\\":", creatorTag);
        searchPos = creatorTag + 1;
        if (idKeyPos == std::string::npos || idKeyPos < lookbackStart) continue;

        int id = 0;
        size_t cursor = 0;
        if (!extractIntField(text, "id", idKeyPos, id, cursor)) continue;

        const size_t windowEnd = std::min(text.size(), creatorTag + kCardFieldWindow);
        const std::string window = text.substr(creatorTag, windowEnd - creatorTag);

        HyruleWorksBuildSummary build;
        build.id = id;
        size_t afterPos = 0;
        extractStringField(window, "username", 0, build.creator, afterPos);
        extractStringField(window, "name", 0, build.name, afterPos);
        extractStringField(window, "description", 0, build.description, afterPos);
        extractStringField(window, "imageUrl", 0, build.imageUrl, afterPos);
        extractStringField(window, "caiFileUrl", 0, build.caiFileUrl, afterPos);

        if (!build.name.empty()) outBuilds.push_back(std::move(build));
    }
}

}  // namespace

std::string hyruleWorksImageCdnUrl(const std::string& rawImageUrl, int width) {
    const size_t markerPos = rawImageUrl.find(kImageBucketMarker);
    if (markerPos == std::string::npos) return rawImageUrl;  // not a storage address

    const size_t pathStart = markerPos + std::string(kImageBucketMarker).size();
    const std::string path = rawImageUrl.substr(pathStart);
    return std::string(kImageCdnHost) + path + "?format=jpeg&width=" + std::to_string(width) + "&quality=80";
}

namespace {

std::string blueprintCdnUrl(const std::string& rawCaiUrl) {
    const size_t markerPos = rawCaiUrl.find(kBlueprintBucketMarker);
    if (markerPos == std::string::npos) return rawCaiUrl;
    const size_t pathStart = markerPos + std::string(kBlueprintBucketMarker).size();
    return std::string(kBlueprintCdnHost) + rawCaiUrl.substr(pathStart);
}

}  // namespace

bool fetchHyruleWorksLatestBuilds(std::vector<HyruleWorksBuildSummary>& outBuilds, std::string& error) {
    const HttpResponse response = HttpClient::get(std::string(kBaseUrl) + "/");
    if (!response.success) {
        error = response.error.empty() ? "Failed to reach HyruleWorks." : response.error;
        return false;
    }

    const std::string text(response.body.begin(), response.body.end());
    parseCatalogCards(text, outBuilds);
    if (outBuilds.empty()) {
        // The home page always lists builds, so none means the page can't be read.
        TOTK_LOG("hyruleworks: no builds parsed from home page bytes=%zu", text.size());
        error = "HyruleWorks is online, but its page has changed and the builds can't be read.";
        return false;
    }
    return true;
}

namespace {

bool parseBuildDetail(const HttpResponse& response, int buildId, HyruleWorksBuildDetail& outDetail,
                      std::string& error) {
    const std::string text(response.body.begin(), response.body.end());
    // Only the build's own data has a creator; "name" and "description" also appear in the page's
    // metadata.
    const size_t creatorTag = text.find("\\\"creator\\\":{");
    if (creatorTag == std::string::npos) {
        error = "Could not read build details (page layout may have changed).";
        return false;
    }

    outDetail.id = buildId;
    size_t afterPos = 0;
    extractStringField(text, "username", creatorTag, outDetail.creator, afterPos);
    extractStringField(text, "name", creatorTag, outDetail.name, afterPos);
    extractStringField(text, "description", creatorTag, outDetail.description, afterPos);
    extractStringArrayField(text, "imageUrls", creatorTag, outDetail.imageUrls, afterPos);
    extractStringField(text, "caiFileUrl", creatorTag, outDetail.caiFileUrl, afterPos);
    extractStringArrayField(text, "tagNames", creatorTag, outDetail.tags, afterPos);
    if (!outDetail.imageUrls.empty()) outDetail.imageUrl = outDetail.imageUrls.front();

    if (outDetail.name.empty()) {
        error = "Could not read build details (page layout may have changed).";
        return false;
    }
    error.clear();
    return true;
}

}  // namespace

bool fetchHyruleWorksBuildDetail(int buildId, HyruleWorksBuildDetail& outDetail, std::string& error) {
    const std::string url = std::string(kBaseUrl) + "/builds/" + std::to_string(buildId);
    const HttpResponse response = HttpClient::get(url);
    if (!response.success) {
        error = response.error.empty() ? "Failed to reach HyruleWorks." : response.error;
        return false;
    }

    return parseBuildDetail(response, buildId, outDetail, error);
}

bool fetchHyruleWorksOlderBuilds(int& below, std::vector<HyruleWorksBuildSummary>& outBuilds, std::string& error) {
    constexpr int kBatch = 20;
    constexpr int kMaxBatches = 4;
    constexpr int kEnoughImportable = 9;

    int importable = 0;
    for (int batch = 0; batch < kMaxBatches && below > 1 && importable < kEnoughImportable; ++batch) {
        std::vector<int> ids;
        std::vector<std::string> urls;
        for (int id = below - 1; id > 0 && static_cast<int>(ids.size()) < kBatch; --id) {
            ids.push_back(id);
            urls.push_back(std::string(kBaseUrl) + "/builds/" + std::to_string(id));
        }

        bool reached = false;
        const std::vector<HttpResponse> responses = HttpClient::getMany(urls);
        for (size_t i = 0; i < ids.size(); ++i) {
            const HttpResponse& response = responses[i];
            if (response.success || response.statusCode == 404) reached = true;
            if (!response.success) {
                if (response.statusCode != 404) error = response.error;
                continue;
            }
            HyruleWorksBuildDetail detail;
            std::string parseError;
            if (!parseBuildDetail(response, ids[i], detail, parseError)) continue;
            if (!detail.caiFileUrl.empty()) ++importable;
            outBuilds.push_back(detail);
        }
        if (!reached) {
            // Keep what earlier batches found; the next page continues from `below`.
            if (!outBuilds.empty()) break;
            if (error.empty()) error = "Failed to reach HyruleWorks.";
            return false;
        }
        below = ids.back();
    }
    TOTK_LOG("hyruleworks: older builds now below=%d found=%zu importable=%d", below, outBuilds.size(), importable);
    return true;
}

bool downloadHyruleWorksBlueprint(const std::string& caiFileUrl, std::vector<uint8_t>& outBytes, std::string& error) {
    if (caiFileUrl.empty()) {
        error = "This build has no downloadable blueprint.";
        return false;
    }

    const HttpResponse response = HttpClient::get(blueprintCdnUrl(caiFileUrl));
    if (!response.success) {
        error = response.error.empty() ? "Failed to download blueprint." : response.error;
        return false;
    }

    outBytes = response.body;
    error.clear();
    return true;
}

}  // namespace totk::net
