#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace totk::save_editor {

// The stamina choices, shared by the Stats tab and the save list's detail panel.
const std::vector<std::string>& staminaLabels();
uint32_t staminaOptionValue(int index);
int staminaSelectionForValue(uint32_t value);

// Index of the choice closest to a raw maxStamina value.
int staminaWheelSegmentIndex(uint32_t value);

}  // namespace totk::save_editor
