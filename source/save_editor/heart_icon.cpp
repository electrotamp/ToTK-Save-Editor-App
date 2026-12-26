#include "save_editor/heart_icon.hpp"

namespace totk::save_editor {

HeartIcon::HeartIcon() {
    this->setFocusable(false);
}

void HeartIcon::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style, brls::FrameContext*) {
    const float cx = x + width * 0.5f;
    const float r = width * 0.25f;
    const NVGcolor color = filled_ ? nvgRGB(224, 70, 90) : nvgRGBA(255, 255, 255, 30);

    nvgFillColor(vg, color);

    nvgBeginPath(vg);
    nvgCircle(vg, cx - r, y + r, r);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgCircle(vg, cx + r, y + r, r);
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgMoveTo(vg, cx - 2.0f * r, y + r);
    nvgLineTo(vg, cx + 2.0f * r, y + r);
    nvgLineTo(vg, cx, y + height);
    nvgClosePath(vg);
    nvgFill(vg);
}

}  // namespace totk::save_editor
