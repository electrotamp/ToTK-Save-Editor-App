#include "save/completism_data.hpp"

#include <nlohmann/json.hpp>

#include "util/resource_loader.hpp"

namespace totk {

CompletismData& CompletismData::instance() {
    static CompletismData data;
    return data;
}

bool CompletismData::loadFromRomfs() {
    try {
        const auto hashJson = nlohmann::json::parse(totk::loadResourceText("data/completism.json"));
        hashGroups_.clear();
        for (auto it = hashJson.begin(); it != hashJson.end(); ++it) {
            std::vector<uint32_t> values;
            for (const auto& value : it.value()) values.push_back(value.get<uint32_t>());
            hashGroups_[it.key()] = std::move(values);
        }
        return true;
    } catch (...) {
        return false;
    }
}

const std::vector<uint32_t>& CompletismData::hashesFor(const std::string& key) const {
    static const std::vector<uint32_t> empty;
    const auto it = hashGroups_.find(key);
    return it == hashGroups_.end() ? empty : it->second;
}

}  // namespace totk
