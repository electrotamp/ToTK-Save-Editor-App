#pragma once

#include <string>
#include <vector>

#include "save/item_types.hpp"

namespace totk {

class VariableStore;

namespace HorseDefaults {

HorseItem createForId(const std::string& id);

void finalizeForStableSave(HorseItem& item, const std::vector<HorseItem>& allHorses, VariableStore* vars);

}  // namespace HorseDefaults

}  // namespace totk
