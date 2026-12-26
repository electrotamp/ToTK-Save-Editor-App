#include "save/caption_parser.hpp"

#include "save/location_names.hpp"
#include "save/marc_file.hpp"
#include "util/totk_log.hpp"

#include <cctype>
#include <cstdio>

namespace totk {

namespace {

constexpr uint32_t kHashYear = 0x9811A3F7u;
constexpr uint32_t kHashMinute = 0x27853BF7u;
constexpr uint32_t kHashHour = 0x23F3D75Eu;
constexpr uint32_t kHashMonth = 0xDFD840D3u;
constexpr uint32_t kHashDay = 0xBD46F485u;
constexpr uint32_t kHashAutosave = 0x25F03CAAu;
constexpr uint32_t kHashJpeg = 0x63696a32u;
// Points to 64 bytes: the location id, then the map layer, both ending in a null.
constexpr uint32_t kHashLocation = 0xF74E0E8Eu;

bool readBoolByHash(const MarcFile& file, uint32_t targetHash, bool& out) {
    for (size_t offset = 0x28; offset < 0x1C0; offset += 8) {
        if (file.readU32(offset) != targetHash) continue;
        out = file.readU8(offset + 4) == 1;
        return true;
    }
    return false;
}

bool readU32ByHash(const MarcFile& file, uint32_t targetHash, uint32_t& out) {
    for (size_t offset = 0x28; offset < 0x1C0; offset += 8) {
        if (file.readU32(offset) != targetHash) continue;
        out = file.readU32(offset + 4);
        return true;
    }
    return false;
}

}  // namespace

bool CaptionParser::loadFromFile(const std::string& path, CaptionMetadata& out, bool includeThumbnail) {
    out = CaptionMetadata{};
    MarcFile file;
    if (!file.loadFromFile(path)) return false;

    uint32_t year = 0;
    uint32_t month = 0;
    uint32_t day = 0;
    uint32_t hour = 0;
    uint32_t minute = 0;
    if (!readU32ByHash(file, kHashYear, year) || !readU32ByHash(file, kHashMonth, month) ||
        !readU32ByHash(file, kHashDay, day) || !readU32ByHash(file, kHashHour, hour) ||
        !readU32ByHash(file, kHashMinute, minute)) {
        return false;
    }

    bool autosave = false;
    readBoolByHash(file, kHashAutosave, autosave);

    out.valid = true;
    out.year = static_cast<int>(year);
    out.month = static_cast<int>(month);
    out.day = static_cast<int>(day);
    out.hour = static_cast<int>(hour);
    out.minute = static_cast<int>(minute);
    out.autosave = autosave;
    out.sortKey = static_cast<int64_t>(year) * 100000000LL + static_cast<int64_t>(month) * 1000000LL +
                  static_cast<int64_t>(day) * 10000LL + static_cast<int64_t>(hour) * 100LL +
                  static_cast<int64_t>(minute);

    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d", out.year, out.month, out.day, out.hour,
                  out.minute);
    out.formattedDate = buffer;

    uint32_t locationOffset = 0;
    if (readU32ByHash(file, kHashLocation, locationOffset) && locationOffset < file.size()) {
        constexpr size_t kLocationBlockBytes = 64;
        out.locationId = file.readString(locationOffset, kLocationBlockBytes);
        const size_t layerOffset = static_cast<size_t>(locationOffset) + out.locationId.size() + 1;
        if (layerOffset < file.size()) {
            out.mapLayer = file.readString(layerOffset, kLocationBlockBytes - (out.locationId.size() + 1));
        }
    }

    if (includeThumbnail) {
        uint32_t jpegOffset = 0;
        if (readU32ByHash(file, kHashJpeg, jpegOffset) && jpegOffset + 4 < file.size()) {
            const uint32_t jpegSize = file.readU32(jpegOffset);
            constexpr uint32_t kMaxJpegBytes = 512u * 1024u;
            const size_t start = static_cast<size_t>(jpegOffset) + 4;
            if (jpegSize > 0 && jpegSize <= kMaxJpegBytes && start < file.size()) {
                const size_t end = start + static_cast<size_t>(jpegSize);
                if (end <= file.size() && end > start) {
                    out.thumbnailJpeg = file.readBytes(start, jpegSize);
                    if (out.thumbnailJpeg.size() < 3 || out.thumbnailJpeg[0] != 0xFF || out.thumbnailJpeg[1] != 0xD8 ||
                        out.thumbnailJpeg[2] != 0xFF) {
                        out.thumbnailJpeg.clear();
                    }
                }
            }
        }
    }

    return true;
}

std::string CaptionParser::displayLocationName(const CaptionMetadata& meta) {
    if (meta.locationId.empty()) return {};

    const auto& table = LocationNames::instance();
    if (meta.mapLayer == "Sky" || meta.mapLayer == "Underground") {
        const std::string layered = table.lookup(meta.locationId + "_" + meta.mapLayer);
        if (!layered.empty()) return layered;
    }
    const std::string exact = table.lookup(meta.locationId);
    if (!exact.empty()) return exact;

    std::string s = meta.locationId;

    static const char* kPrefixes[] = {"Cave_", "Dungeon_", "Field_", "Castle_", "Town_", "Room_"};
    for (const char* prefix : kPrefixes) {
        const size_t len = std::char_traits<char>::length(prefix);
        if (s.size() > len && s.compare(0, len, prefix) == 0) {
            s = s.substr(len);
            break;
        }
    }

    // The number only tells apart places with the same name.
    const size_t lastUnderscore = s.find_last_of('_');
    if (lastUnderscore != std::string::npos && lastUnderscore + 1 < s.size()) {
        bool allDigits = true;
        for (size_t i = lastUnderscore + 1; i < s.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(s[i]))) {
                allDigits = false;
                break;
            }
        }
        if (allDigits) s = s.substr(0, lastUnderscore);
    }

    // "CentralHyrule" becomes "Central Hyrule".
    std::string pretty;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '_') {
            if (!pretty.empty() && pretty.back() != ' ') pretty += ' ';
            continue;
        }
        if (i > 0 && std::isupper(static_cast<unsigned char>(c)) &&
            std::islower(static_cast<unsigned char>(s[i - 1]))) {
            pretty += ' ';
        }
        pretty += c;
    }
    if (pretty.empty()) pretty = meta.locationId;

    if (meta.mapLayer == "Underground") {
        pretty += " (Depths)";
    } else if (meta.mapLayer == "Sky") {
        pretty += " (Sky)";
    }

    return pretty;
}

}  // namespace totk
