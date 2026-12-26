#include "util/icon_atlas.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/cache_helper.hpp>
#include <borealis/views/image.hpp>
#include <nanovg.h>
#include <nlohmann/json.hpp>

#include "util/resource_loader.hpp"
#include "util/totk_log.hpp"

namespace totk {

namespace {

constexpr const char* kSheetPath = "assets/icon_atlas/atlas_0.png";
constexpr const char* kManifestPath = "assets/icon_atlas/manifest.json";

}  // namespace

IconAtlas& IconAtlas::instance() {
    static IconAtlas atlas;
    return atlas;
}

bool IconAtlas::load() {
    if (!entries_.empty()) return loadSheet();

    try {
        const auto manifest = nlohmann::json::parse(totk::loadResourceText(kManifestPath));
        const auto& entries = manifest.at("entries");
        entries_.reserve(entries.size());
        for (const auto& [path, entry] : entries.items()) {
            entries_.emplace(path, Rect{entry.at("x"), entry.at("y"), entry.at("w"), entry.at("h")});
        }
    } catch (const std::exception& ex) {
        entries_.clear();
        TOTK_LOG("icon_atlas load failed: %s", ex.what());
        return false;
    }
    TOTK_LOG("icon_atlas entries=%zu", entries_.size());
    return loadSheet();
}

bool IconAtlas::loadSheet() {
    // Borealis looks the sheet up under this key, and may drop it from its cache.
    const std::string cacheKey = std::string("@res/") + kSheetPath;
    if (brls::TextureCache::instance().hasCacheKey(cacheKey)) return true;

    const std::string filePath = std::string(BRLS_RESOURCES) + kSheetPath;
    const int texture = nvgCreateImage(brls::Application::getNVGContext(), filePath.c_str(), 0);
    if (texture <= 0) {
        TOTK_LOG("icon_atlas sheet load failed %s", filePath.c_str());
        return false;
    }
    brls::TextureCache::instance().addCache(cacheKey, static_cast<size_t>(texture));
    return true;
}

bool IconAtlas::apply(brls::Image* image, const std::string& iconPath) {
    if (!load()) return false;

    const auto entry = entries_.find(iconPath);
    if (entry == entries_.end()) return false;

    const Rect& rect = entry->second;
    image->setImageFromAtlasRes(kSheetPath, rect.x, rect.y, rect.w, rect.h);
    return image->getOriginalImageWidth() > 0.0f && image->getOriginalImageHeight() > 0.0f;
}

}  // namespace totk
