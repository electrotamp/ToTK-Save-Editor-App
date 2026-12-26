#pragma once

#include <string>
#include <vector>

namespace totk {

std::string loadFileText(const std::string& path);
bool writeFileText(const std::string& path, const std::string& content);
bool ensureParentDirectory(const std::string& filePath);

struct FileBrowserEntry {
    std::string name;
    std::string fullPath;
    bool isDirectory = false;
};

// extensionFilter, if set, limits the files to that ending in any case, such as ".cai". Folders are
// always listed.
std::vector<FileBrowserEntry> listDirectoryEntries(const std::string& directoryPath,
                                                   const std::string& extensionFilter);

}  // namespace totk
