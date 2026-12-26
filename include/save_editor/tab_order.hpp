#pragma once

#include <string>

namespace totk::save_editor {

std::string tabDisplayName(const std::string& tabId);

// The tabs that L and R lead to, going around at both ends.
void tabNeighbors(const std::string& tabId, std::string& prevId, std::string& nextId);

}  // namespace totk::save_editor
