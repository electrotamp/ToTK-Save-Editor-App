#pragma once

#include <cstdint>
#include <string>

namespace totk::net {

struct UpdateInfo {
    std::string version;  // such as "1.1.0"
    std::string downloadUrl;
    std::string sha256;  // GitHub's own hash of that file, lowercase hex
    uint64_t size = 0;
};

std::string currentVersionString();

// Compares major.minor.patch. Missing or non-numeric parts count as 0.
bool isNewerVersion(const std::string& latest, const std::string& current);

// Reads GitHub's latest-release answer. Never throws.
bool parseLatestRelease(const std::string& json, UpdateInfo& outInfo, std::string& error);

// Blocks; run it with brls::async.
bool fetchLatestRelease(UpdateInfo& outInfo, std::string& error);

// Downloads an update on its own thread and checks it. Nothing that is in use
// is touched: the checked file waits beside the app, and is swapped in when
// the app exits (see platform/update_install.h).
class UpdateDownload {
public:
    enum class State { Idle, Downloading, Checking, Ready, Failed, Cancelled };

    static void begin(const UpdateInfo& info);  // no-op while one is running
    static void cancel();
    static State state();
    static int percent();
    static std::string error();
    // Call before the app shuts networking down.
    static void stopAndWait();
};

// Whether to check for updates at startup; on by default. Checking by hand always works.
bool autoCheckEnabled();
void setAutoCheckEnabled(bool enabled);

}  // namespace totk::net
