#pragma once

#include <cstdio>
#include <string>

#ifndef TOTK_BUILD_ID
#define TOTK_BUILD_ID __DATE__ " " __TIME__
#endif

namespace totk {

void logMessage(const char* fmt, ...);
void logSessionStart();

// A save's path without the name of its backup folder, which often contains a console user's name.
std::string savePathForLog(const std::string& path);

}  // namespace totk

#define TOTK_LOG(fmt, ...) totk::logMessage(fmt, ##__VA_ARGS__)
