#pragma once

#include <borealis/core/box.hpp>

namespace totk::save_editor {

// A Box with a soft glow around it and a thin outline.
class GlowPanel : public brls::Box {
public:
    GlowPanel();

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;

private:
    // Faint on purpose; the outline is what stands out.
    NVGcolor glowColor_ = nvgRGBA(0, 90, 80, 13);
    float glowSpread_ = 18.0f;
    float panelCornerRadius_ = 12.0f;
    NVGcolor strokeColor_ = nvgRGBA(0, 255, 204, 160);
    float strokeWidth_ = 2.0f;
};

}  // namespace totk::save_editor
