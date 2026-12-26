#pragma once

#include <borealis/core/view.hpp>

namespace totk::save_editor {

// A heart made of two circles and a triangle.
class HeartIcon : public brls::View {
public:
    HeartIcon();

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;

    void setFilled(bool filled) { filled_ = filled; }

private:
    bool filled_ = true;
};

}  // namespace totk::save_editor
