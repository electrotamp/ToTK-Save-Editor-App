#pragma once

#include <string>
#include <unordered_map>

namespace totk {

// Maps internal location ids to the names the game shows, such as "Cave_CentralHyrule_0018" to
// "Royal Hidden Passage". Returns an empty string for unknown ids.
class LocationNames {
public:
    static LocationNames& instance();

    std::string lookup(const std::string& id) const;

private:
    LocationNames();
    void load();

    std::unordered_map<std::string, std::string> names_;
};

}  // namespace totk
