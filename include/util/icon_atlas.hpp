#pragma once

#include <string>
#include <unordered_map>

namespace brls {
class Image;
}

namespace totk {

// Every item icon, packed into one picture by scripts/build_icon_atlas.py.
class IconAtlas {
public:
    static IconAtlas& instance();

    // Loads the atlas ahead of its first use.
    bool load();

    // Returns false if there is no icon for this path.
    bool apply(brls::Image* image, const std::string& iconPath);

private:
    struct Rect {
        float x;
        float y;
        float w;
        float h;
    };

    bool loadSheet();

    std::unordered_map<std::string, Rect> entries_;
};

}  // namespace totk
