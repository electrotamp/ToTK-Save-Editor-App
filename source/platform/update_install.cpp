#include "platform/update_install.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "util/totk_log.hpp"

namespace {

constexpr const char* kDefaultInstallPath = "sdmc:/switch/totk-save-editor/totk_save_editor.nro";
constexpr const char* kDownloadSuffix = ".update";
constexpr const char* kPreviousSuffix = "-previous.nro";

struct Paths {
    std::string install = kDefaultInstallPath;
    std::string running;
    std::string download;
};

// Made on first use and never freed. A C++ global wouldn't work: totk_update_startup() runs before
// globals are constructed, and totk_update_finish() after they are destroyed.
Paths& paths() {
    static Paths* instance;
    if (!instance) instance = new Paths();
    return *instance;
}

bool gScheduled = false;
bool gRestart = false;

bool endsWith(const std::string& text, const std::string& end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

bool exists(const std::string& path) {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return false;
    std::fclose(file);
    return true;
}

std::string downloadPath() {
    return paths().install + kDownloadSuffix;
}

std::string previousPath() {
    return paths().install.substr(0, paths().install.size() - std::strlen(".nro")) + kPreviousSuffix;
}

uint32_t readU32(const unsigned char* data) {
    return data[0] | (data[1] << 8) | (data[2] << 16) | (static_cast<uint32_t>(data[3]) << 24);
}

uint64_t readU64(const unsigned char* data) {
    return readU32(data) | (static_cast<uint64_t>(readU32(data + 4)) << 32);
}

// Old app -> previous, download -> app. On failure the old app is put back.
bool swapIn() {
    const std::string download = downloadPath();
    const std::string previous = previousPath();
    const bool hadApp = exists(paths().install);
    if (hadApp) {
        std::remove(previous.c_str());
        if (std::rename(paths().install.c_str(), previous.c_str()) != 0) {
            TOTK_LOG("updater: could not move the old version aside; nothing changed");
            return false;
        }
    }
    if (std::rename(download.c_str(), paths().install.c_str()) != 0) {
        const bool restored = !hadApp || std::rename(previous.c_str(), paths().install.c_str()) == 0;
        TOTK_LOG("updater: could not move the update into place; old version restored=%d", restored ? 1 : 0);
        return false;
    }
    TOTK_LOG("updater: installed %s", paths().install.c_str());
    return true;
}

}  // namespace

extern "C" {

bool totk_update_valid_app(const char* path, uint64_t expectedSize) {
    FILE* file = std::fopen(path, "rb");
    if (!file) return false;
    std::fseek(file, 0, SEEK_END);
    const long end = std::ftell(file);
    const uint64_t size = end > 0 ? static_cast<uint64_t>(end) : 0;

    // NroStart (0x10 bytes), then NroHeader: "NRO0", version, code size.
    unsigned char header[12];
    unsigned char assets[0x38];
    bool ok = size > 0x80 && (expectedSize == 0 || size == expectedSize) && std::fseek(file, 0x10, SEEK_SET) == 0 &&
              std::fread(header, sizeof(header), 1, file) == 1 && std::memcmp(header, "NRO0", 4) == 0;
    if (ok) {
        // This app's icon, name and data follow the code, each with an offset
        // and a size. All of them have to be inside the file.
        const uint64_t codeSize = readU32(header + 8);
        ok = codeSize < size && std::fseek(file, static_cast<long>(codeSize), SEEK_SET) == 0 &&
             std::fread(assets, sizeof(assets), 1, file) == 1 && std::memcmp(assets, "ASET", 4) == 0;
        for (int i = 0; ok && i < 3; ++i) {
            const uint64_t offset = readU64(assets + 8 + i * 16);
            const uint64_t length = readU64(assets + 16 + i * 16);
            const uint64_t room = size - codeSize;
            ok = offset <= room && length <= room - offset && (i != 2 || length > 0);
        }
    }
    std::fclose(file);
    return ok;
}

const char* totk_update_startup(const char* argv0) {
    std::string path = argv0 ? argv0 : "";
    if (path.rfind("sdmc:/", 0) != 0) path = !path.empty() && path.front() == '/' ? "sdmc:" + path : "";

    gScheduled = gRestart = false;
    paths().install = kDefaultInstallPath;

    const std::string downloadEnd = std::string(".nro") + kDownloadSuffix;
    if (endsWith(path, downloadEnd)) {
        paths().install = path.substr(0, path.size() - std::strlen(kDownloadSuffix));
    } else if (endsWith(path, kPreviousSuffix)) {
        paths().install = path.substr(0, path.size() - std::strlen(kPreviousSuffix)) + ".nro";
    } else if (endsWith(path, ".nro")) {
        paths().install = path;
    } else {
        path.clear();
    }
    paths().running = path;
    paths().download = downloadPath();

    if (path.empty() || endsWith(path, downloadEnd)) {
        // Versions 1.0.x start the download itself, and don't say where it is.
        if (totk_update_valid_app(paths().download.c_str(), 0)) {
            paths().running = swapIn() ? paths().install : paths().download;
        } else if (path.empty()) {
            paths().running = paths().install;
        }
    } else if (path != paths().install) {
        // The kept previous version was started. If the power went out between
        // the two renames it is the only one left, so it becomes the app again.
        if (!exists(paths().install) && std::rename(path.c_str(), paths().install.c_str()) == 0) {
            TOTK_LOG("updater: unfinished update undone, previous version restored");
            paths().running = paths().install;
        }
        std::remove(paths().download.c_str());
    } else {
        std::remove(paths().download.c_str());  // left over from a cancelled or failed download
    }
    return paths().running.c_str();
}

const char* totk_update_finish(void) {
    if (!gScheduled) return nullptr;
    gScheduled = false;
    const bool installed = swapIn();
    return installed && gRestart ? paths().install.c_str() : nullptr;
}

void totk_update_confirm(void) {
    if (paths().running != paths().install) return;
    if (std::remove(previousPath().c_str()) == 0) TOTK_LOG("updater: new version started, previous one removed");
}

const char* totk_update_download_path(void) {
    paths().download = downloadPath();
    return paths().download.c_str();
}

void totk_update_schedule(bool restart) {
    gScheduled = true;
    gRestart = restart;
}

bool totk_update_scheduled(void) {
    return gScheduled;
}

}  // extern "C"
