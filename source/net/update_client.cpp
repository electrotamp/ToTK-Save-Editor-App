#include "net/update_client.hpp"

#include "net/http_client.hpp"
#include "platform/update_install.h"
#include "util/file_text.hpp"
#include "util/totk_log.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include <mbedtls/sha256.h>
#include <switch.h>

namespace totk::net {

namespace {

constexpr const char* kReleasesApiUrl = "https://api.github.com/repos/electrotamp/ToTK-Save-Editor-App/releases/latest";
constexpr const char* kAssetName = "totk_save_editor.nro";
constexpr const char* kSettingsPath = "sdmc:/switch/totk-save-editor/update_settings.json";

std::vector<int> parseVersionParts(const std::string& version) {
    std::vector<int> parts;
    size_t start = 0;
    while (start <= version.size()) {
        const size_t dot = version.find('.', start);
        const std::string part = version.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        int value = 0;
        for (char c : part) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                value = 0;
                break;
            }
            value = value * 10 + (c - '0');
        }
        parts.push_back(value);
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    return parts;
}

std::string stripLeadingV(const std::string& tag) {
    if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) return tag.substr(1);
    return tag;
}

}  // namespace

std::string currentVersionString() {
    return APP_VERSION_STRING;
}

bool isNewerVersion(const std::string& latest, const std::string& current) {
    const std::vector<int> latestParts = parseVersionParts(latest);
    const std::vector<int> currentParts = parseVersionParts(current);
    const size_t count = std::max(latestParts.size(), currentParts.size());
    for (size_t i = 0; i < count; ++i) {
        const int latestValue = i < latestParts.size() ? latestParts[i] : 0;
        const int currentValue = i < currentParts.size() ? currentParts[i] : 0;
        if (latestValue != currentValue) return latestValue > currentValue;
    }
    return false;
}

bool parseLatestRelease(const std::string& text, UpdateInfo& outInfo, std::string& error) {
    outInfo = {};
    try {
        const nlohmann::json json = nlohmann::json::parse(text);
        outInfo.version = stripLeadingV(json.at("tag_name").get<std::string>());
        for (const auto& asset : json.at("assets")) {
            if (asset.at("name").get<std::string>() != kAssetName) continue;
            outInfo.downloadUrl = asset.at("browser_download_url").get<std::string>();
            outInfo.size = asset.at("size").get<uint64_t>();
            const std::string digest = asset.at("digest").get<std::string>();
            const std::string kind = "sha256:";
            if (digest.rfind(kind, 0) == 0) outInfo.sha256 = digest.substr(kind.size());
            break;
        }
    } catch (const std::exception&) {
        error = "Could not read release info (unexpected response).";
        return false;
    }
    if (outInfo.version.empty()) {
        error = "Release response had no version tag.";
        return false;
    }
    if (outInfo.downloadUrl.rfind("https://", 0) != 0) {
        error = "Latest release has no " + std::string(kAssetName) + " asset.";
        return false;
    }
    if (outInfo.sha256.size() != 64 || outInfo.size == 0) {
        error = "The latest release can't be verified.";
        return false;
    }
    error.clear();
    return true;
}

bool fetchLatestRelease(UpdateInfo& outInfo, std::string& error) {
    const HttpResponse response = HttpClient::get(kReleasesApiUrl);
    if (!response.success) {
        error = response.error.empty() ? "Failed to reach GitHub." : response.error;
        return false;
    }
    return parseLatestRelease(std::string(response.body.begin(), response.body.end()), outInfo, error);
}

namespace {

std::atomic<UpdateDownload::State> gState{UpdateDownload::State::Idle};
std::atomic<bool> gCancel{false};
std::atomic<int> gPercent{0};
std::mutex gErrorMutex;
std::string gError;
std::thread gThread;

void fail(const std::string& message) {
    TOTK_LOG("updater: %s", message.c_str());
    {
        std::lock_guard<std::mutex> lock(gErrorMutex);
        gError = message;
    }
    gState = UpdateDownload::State::Failed;
}

// Reads the file back from the SD card, so a bad write is caught too.
std::string sha256OfFile(const std::string& path) {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return {};
    mbedtls_sha256_context context;
    mbedtls_sha256_init(&context);
    mbedtls_sha256_starts_ret(&context, 0);
    std::vector<unsigned char> buffer(256 * 1024);
    size_t count = 0;
    while (!gCancel && (count = std::fread(buffer.data(), 1, buffer.size(), file)) > 0) {
        mbedtls_sha256_update_ret(&context, buffer.data(), count);
    }
    const bool readOk = !std::ferror(file);
    std::fclose(file);
    unsigned char digest[32];
    mbedtls_sha256_finish_ret(&context, digest);
    mbedtls_sha256_free(&context);
    if (!readOk) return {};
    std::string hex;
    for (unsigned char byte : digest) {
        hex += "0123456789abcdef"[byte >> 4];
        hex += "0123456789abcdef"[byte & 15];
    }
    return hex;
}

void runDownload(const UpdateInfo& info) {
    const std::string path = totk_update_download_path();
    s64 freeBytes = 0;
    FsFileSystem* card = fsdevGetDeviceFileSystem("sdmc");
    if (card && R_SUCCEEDED(fsFsGetFreeSpace(card, "/", &freeBytes)) &&
        static_cast<uint64_t>(freeBytes) < info.size + 4 * 1024 * 1024) {
        fail("There is not enough free space on the SD card.");
        return;
    }
    totk::ensureParentDirectory(path);

    std::string error;
    const bool downloaded = HttpClient::download(
        info.downloadUrl, path, info.size,
        [&info](uint64_t done) {
            gPercent = static_cast<int>(std::min<uint64_t>(100, done * 100 / info.size));
            return !gCancel.load();
        },
        error);
    if (downloaded && !gCancel) {
        gState = UpdateDownload::State::Checking;
        const std::string hash = sha256OfFile(path);
        if (!gCancel && (hash != info.sha256 || !totk_update_valid_app(path.c_str(), info.size))) {
            std::remove(path.c_str());
            fail("The downloaded file is damaged. Nothing was changed; please try again.");
            return;
        }
    }
    if (gCancel) {
        std::remove(path.c_str());
        gState = UpdateDownload::State::Cancelled;
    } else if (!downloaded) {
        std::remove(path.c_str());
        fail("The download did not finish (" + error + "). Nothing was changed.");
    } else {
        TOTK_LOG("updater: version %s downloaded and verified", info.version.c_str());
        gState = UpdateDownload::State::Ready;
    }
}

}  // namespace

void UpdateDownload::begin(const UpdateInfo& info) {
    if (state() == State::Downloading || state() == State::Checking) return;
    if (gThread.joinable()) gThread.join();
    gCancel = false;
    gPercent = 0;
    gState = State::Downloading;
    try {
        gThread = std::thread([info]() {
            appletSetAutoSleepDisabled(true);
            try {
                runDownload(info);
            } catch (const std::exception& ex) {
                fail(std::string("Update failed: ") + ex.what());
            }
            appletSetAutoSleepDisabled(false);
        });
    } catch (const std::exception& ex) {
        fail(std::string("Could not start the download: ") + ex.what());
    }
}

void UpdateDownload::cancel() {
    gCancel = true;
}
UpdateDownload::State UpdateDownload::state() {
    return gState;
}
int UpdateDownload::percent() {
    return gPercent;
}

std::string UpdateDownload::error() {
    std::lock_guard<std::mutex> lock(gErrorMutex);
    return gError;
}

void UpdateDownload::stopAndWait() {
    gCancel = true;
    if (gThread.joinable()) gThread.join();
}

bool autoCheckEnabled() {
    const std::string text = totk::loadFileText(kSettingsPath);
    if (text.empty()) return true;
    const nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object()) return true;
    return json.value("auto_check_enabled", true);
}

void setAutoCheckEnabled(bool enabled) {
    nlohmann::json json;
    json["auto_check_enabled"] = enabled;
    totk::writeFileText(kSettingsPath, json.dump(2));
}

}  // namespace totk::net
