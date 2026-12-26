#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace totk {

struct CaptionMetadata {
    bool valid = false;
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    bool autosave = false;
    int64_t sortKey = 0;
    std::string formattedDate;
    std::vector<uint8_t> thumbnailJpeg;

    // Internal location id, such as "Cave_CentralHyrule_0018", and map layer ("Ground", "Sky" or
    // "Underground"). Empty if the save doesn't have them.
    std::string locationId;
    std::string mapLayer;
};

class CaptionParser {
public:
    static bool loadFromFile(const std::string& path, CaptionMetadata& out, bool includeThumbnail = true);

    // Name to show for the location: the game's own if it is known, otherwise a readable form of the
    // id. Empty without an id.
    static std::string displayLocationName(const CaptionMetadata& meta);
};

}  // namespace totk
