#pragma once

#include <borealis.hpp>
#include <functional>
#include <string>
#include <vector>

namespace totk::ui {

// One card. `loadIcon` fills its empty thumbnail once the card exists. Without `onSelect` the card
// can't be focused.
struct AutobuildCardSpec {
    std::string title;
    std::string statusText;
    NVGcolor statusColor{};
    std::function<bool(brls::Image*)> loadIcon;
    std::function<void()> onSelect;
};

// Adds the cards to `content` as a grid. `outThumbs`, if given, gets one thumbnail per card in the
// same order, for pictures that arrive later.
void buildAutobuildCardGrid(brls::Box* content, int columns, const std::vector<AutobuildCardSpec>& cards,
                            std::vector<brls::Image*>* outThumbs = nullptr);

// Runs the loaders a few per frame, because loading many textures in one frame can crash the app.
// `stillValid` is asked before each group, and returns false once the views may be gone.
void applyAutobuildIconsStaggered(std::vector<brls::Image*> thumbs,
                                  std::vector<std::function<bool(brls::Image*)>> loaders,
                                  std::function<bool()> stillValid, int perFrame = 4);

}  // namespace totk::ui
