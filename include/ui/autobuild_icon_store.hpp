#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace totk::ui {

// Preview pictures are stored by blueprint content rather than by position, because the game reuses
// positions for new builds.
std::string autobuildIconKey(const std::vector<uint8_t>& combinedActorInfo);
std::string autobuildIconPath(const std::string& blueprintKey);

// `imageBytes` is a JPEG.
bool saveAutobuildIcon(const std::vector<uint8_t>& combinedActorInfo, const std::vector<uint8_t>& imageBytes);

// Empty if there is no picture for this blueprint.
std::vector<uint8_t> loadAutobuildIcon(const std::vector<uint8_t>& combinedActorInfo);

}  // namespace totk::ui
