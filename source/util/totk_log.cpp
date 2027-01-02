#include "util/totk_log.hpp"

#include <cstdarg>
#include <cstdio>
#include <string>

extern "C" {

void totk_log_session_start(void) {
    totk::logSessionStart();
}

void totk_logf(const char* fmt, ...) {
    char buffer[768];
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    totk::logMessage("%s", buffer);
}

}  // extern "C"

namespace totk {

namespace {

constexpr const char* kLogPath = "sdmc:/totk-save-editor.log";
constexpr long kMaxLogSize = 1024 * 1024;

// Also goes to stderr, which nxlink shows on a PC.
void writeLogLine(const char* text) {
    std::fprintf(stderr, "[totk] %s\n", text);
    std::fflush(stderr);
    if (FILE* file = std::fopen(kLogPath, "a")) {
        std::fprintf(file, "[totk] %s\n", text);
        std::fclose(file);
    }
}

// Keeps one older log beside the current one instead of growing for ever.
void startNewLogIfLarge() {
    FILE* file = std::fopen(kLogPath, "rb");
    if (!file) return;
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fclose(file);
    if (size < kMaxLogSize) return;
    const std::string older = std::string(kLogPath) + ".old";
    std::remove(older.c_str());
    std::rename(kLogPath, older.c_str());
}

}  // namespace

void logMessage(const char* fmt, ...) {
    char body[768];
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(body, sizeof(body), fmt, args);
    va_end(args);
    writeLogLine(body);
}

void logSessionStart() {
    startNewLogIfLarge();
    writeLogLine("");
    writeLogLine("====================");
    logMessage("session start build=%s", TOTK_BUILD_ID);
}

std::string savePathForLog(const std::string& path) {
    if (path.rfind("totk:", 0) == 0) return path;
    size_t end = path.rfind("/slot_0");
    if (end == std::string::npos) end = path.rfind('/');
    // The second save file of the Switch 2 Edition is one folder deeper.
    if (end != std::string::npos && end >= 3 && path.compare(end - 3, 3, "/01") == 0) end -= 3;
    const size_t start = end == std::string::npos || end == 0 ? std::string::npos : path.rfind('/', end - 1);
    if (start == std::string::npos) return path;
    return path.substr(0, start + 1) + "(save name)" + path.substr(end);
}

}  // namespace totk
