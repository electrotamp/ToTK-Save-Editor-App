#pragma once

#include <borealis/core/box.hpp>
#include <borealis/core/view.hpp>
#include <string>
#include <vector>

#include "ui/zonai_wisp_simulator.hpp"

namespace brls {
class AppletFrame;
}

namespace totk::ui {

class ZonaiWispOverlay : public brls::View {
public:
    ZonaiWispOverlay();

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;
    void willAppear(bool resetState = false) override;

private:
    struct ScreenPoint {
        float x = 0.0f;
        float y = 0.0f;
        float width = 0.0f;
        float alpha = 0.0f;
    };

    bool isOnScreen(float px, float py, float x, float y, float width, float height) const;

    void buildScreenRibbon(const std::vector<float>& xs, const std::vector<float>& ys, int pointCount, int subdiv,
                           float baseAlpha, float headWidth, float x, float y, float width, float height,
                           const WispProfile& profile);

    void drawWisp(NVGcontext* vg, float x, float y, float width, float height, const WispEntity& wisp,
                  const WispProfile& profile, WispSimulator& simulator);
    void drawFragment(NVGcontext* vg, float x, float y, float width, float height, const WispFragment& fragment,
                      const WispProfile& profile, WispSimulator& simulator);

    std::vector<WispPoint2> sampledPath_;
    std::vector<float> scratchPx_;
    std::vector<float> scratchPy_;
    std::vector<ScreenPoint> screenRibbon_;
};

// Adds a full-screen wisp layer behind existing content. Returns nullptr if wisps are disabled.
ZonaiWispOverlay* attachWispOverlay(brls::Box* parent);

// Full-screen background picture. brls::Image isn't used because it sizes itself from its texture
// and wouldn't fill the screen.
class EditorWallpaper : public brls::View {
public:
    EditorWallpaper();

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;
};

// Adds the wallpaper with the wisps above it, both behind the parent's content.
void attachEditorBackground(brls::Box* parent);

// Shows `text` centered in the header instead of the frame's own title, which would cover the logo
// in the wallpaper.
void setCenteredHeaderTitle(brls::AppletFrame* frame, const std::string& text);

}  // namespace totk::ui
