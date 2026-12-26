#include "ui/autobuild_slot_picker.hpp"

#include "app/app_state.hpp"
#include "platform/switch_save_mount.hpp"
#include "save/save_editor.hpp"
#include "ui/autobuild_card.hpp"
#include "ui/autobuild_icon_store.hpp"
#include "ui/zonai_wisp_overlay.hpp"
#include "util/image_loader.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/box.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/views/applet_frame.hpp>
#include <borealis/views/header.hpp>
#include <borealis/views/label.hpp>
#include <borealis/views/scrolling_frame.hpp>

#include <memory>
#include <unordered_map>

namespace totk::ui {

namespace {

constexpr int kGridColumns = 3;

brls::View* findFirstFocusable(brls::View* view) {
    if (!view) return nullptr;
    if (view->isFocusable()) return view;
    if (auto* box = dynamic_cast<brls::Box*>(view)) {
        for (brls::View* child : box->getChildren()) {
            if (brls::View* found = findFirstFocusable(child)) return found;
        }
    }
    return nullptr;
}

class AutobuildSlotPickerActivity : public brls::Activity {
public:
    explicit AutobuildSlotPickerActivity(std::function<void(AutobuildImportTarget)> onPicked)
        : onPicked_(std::move(onPicked)) {}

    ~AutobuildSlotPickerActivity() override { *aliveFlag_ = false; }

    brls::View* createContentView() override {
        auto* root = new brls::Box();
        root->setAxis(brls::Axis::COLUMN);
        root->setWidthPercentage(100);
        root->setHeightPercentage(100);
        root->setPadding(16, 16, 16, 16);

        auto* listFrame = new brls::ScrollingFrame();
        listFrame->setGrow(1.0f);
        listFrame->setWidthPercentage(100);
        listFrame->setScrollingBehavior(brls::ScrollingBehavior::CENTERED);
        listFrame->setFocusable(false);

        auto* listBox = new brls::Box();
        listBox->setAxis(brls::Axis::COLUMN);
        listBox->setWidthPercentage(100);
        listFrame->setContentView(listBox);
        root->addView(listFrame);

        auto& editor = AppState::instance().editor();
        const auto favoriteSlots = editor.autobuilderFavoriteSlots();
        const auto& allSlots = editor.autobuilderSlots();

        // All thumbnails in one go, so the cache is mounted only once.
        std::vector<size_t> iconKeys;
        std::vector<size_t> iconDraftPositions;
        for (const auto& slot : favoriteSlots) {
            if (!slot.occupied || slot.draftPosition >= allSlots.size()) continue;
            const int sv = allSlots[slot.draftPosition].slotValue;
            if (sv < 0) continue;
            iconKeys.push_back(static_cast<size_t>(sv));
            iconDraftPositions.push_back(slot.draftPosition);
        }
        for (const auto& slot : allSlots) {
            if (slot.favorite || slot.blueprint.empty() || slot.slotValue < 0) continue;
            iconKeys.push_back(static_cast<size_t>(slot.slotValue));
            iconDraftPositions.push_back(static_cast<size_t>(slot.index));
        }
        auto iconBytes = std::make_shared<std::vector<std::vector<uint8_t>>>();
        if (AppState::instance().consoleThumbnailsApply()) {
            totk::SwitchSaveMount::readAutobuildDraftIcons(iconKeys, *iconBytes);
        } else {
            iconBytes->assign(iconKeys.size(), {});
        }
        auto positionToIconIndex = std::make_shared<std::unordered_map<size_t, size_t>>();
        for (size_t i = 0; i < iconDraftPositions.size(); ++i) (*positionToIconIndex)[iconDraftPositions[i]] = i;

        // Runs over later frames, so what it needs is shared rather than referenced.
        auto loadIconFor = [iconBytes, positionToIconIndex](size_t draftPosition,
                                                            const std::vector<uint8_t>& blueprint) {
            return [iconBytes, positionToIconIndex, draftPosition, blueprint](brls::Image* thumb) {
                const auto savedIcon = totk::ui::loadAutobuildIcon(blueprint);
                if (!savedIcon.empty() && totk::loadJpegFromMem(thumb, savedIcon)) return true;
                const auto it = positionToIconIndex->find(draftPosition);
                if (it != positionToIconIndex->end()) return totk::loadPngFromMem(thumb, (*iconBytes)[it->second]);
                return false;
            };
        };

        std::vector<brls::Image*> pendingThumbs;
        std::vector<std::function<bool(brls::Image*)>> pendingLoaders;

        int occupiedFavorites = 0;
        for (const auto& slot : favoriteSlots) {
            if (slot.occupied) ++occupiedFavorites;
        }

        auto* favoritesHeader = new brls::Header();
        favoritesHeader->setTitle("Favorites (" + std::to_string(occupiedFavorites) + "/" +
                                  std::to_string(totk::SaveEditor::kMaxAutobuildFavorites) + ")");
        listBox->addView(favoritesHeader);

        std::vector<AutobuildCardSpec> favoriteCards;
        for (const auto& slot : favoriteSlots) {
            AutobuildCardSpec spec;
            spec.title = "Favorite " + std::to_string(slot.favoriteIndex + 1);
            spec.statusText = slot.occupied ? "In use, will be replaced" : "Empty";
            spec.statusColor = slot.occupied ? nvgRGB(120, 200, 120) : nvgRGB(140, 140, 140);

            const int favoriteIndex = slot.favoriteIndex;
            auto onPicked = onPicked_;
            spec.onSelect = [favoriteIndex, onPicked]() {
                AutobuildImportTarget target;
                target.isFavorite = true;
                target.favoriteIndex = favoriteIndex;
                brls::Application::popActivity(brls::TransitionAnimation::FADE, [target, onPicked]() {
                    if (onPicked) onPicked(target);
                });
            };
            favoriteCards.push_back(std::move(spec));
        }
        std::vector<brls::Image*> favoriteThumbs;
        buildAutobuildCardGrid(listBox, kGridColumns, favoriteCards, &favoriteThumbs);
        for (size_t i = 0; i < favoriteSlots.size(); ++i) {
            pendingThumbs.push_back(favoriteThumbs[i]);
            pendingLoaders.push_back(
                favoriteSlots[i].occupied
                    ? loadIconFor(favoriteSlots[i].draftPosition, allSlots[favoriteSlots[i].draftPosition].blueprint)
                    : std::function<bool(brls::Image*)>{});
        }

        auto* historyHeader = new brls::Header();
        historyHeader->setTitle("History");
        historyHeader->setMarginTop(14);
        listBox->addView(historyHeader);

        std::vector<AutobuildCardSpec> historyCards;
        AutobuildCardSpec newestHistory;
        newestHistory.title = "New History Entry";
        newestHistory.statusText = "Replaces the oldest build that isn't a Favorite";
        newestHistory.statusColor = nvgRGB(150, 160, 210);
        auto onPicked = onPicked_;
        newestHistory.onSelect = [onPicked]() {
            AutobuildImportTarget target;
            target.isFavorite = false;
            brls::Application::popActivity(brls::TransitionAnimation::FADE, [target, onPicked]() {
                if (onPicked) onPicked(target);
            });
        };
        historyCards.push_back(std::move(newestHistory));
        buildAutobuildCardGrid(listBox, kGridColumns, historyCards, nullptr);

        applyAutobuildIconsStaggered(pendingThumbs, pendingLoaders, [aliveFlag = aliveFlag_]() { return *aliveFlag; });

        root->registerAction(
            "Cancel", brls::BUTTON_B,
            [](brls::View*) {
                brls::Application::popActivity(brls::TransitionAnimation::FADE);
                return true;
            },
            false, true);

        auto* frame = new brls::AppletFrame(root);
        totk::ui::setCenteredHeaderTitle(frame, "Choose Autobuild Slot");
        totk::ui::attachEditorBackground(frame);

        brls::View* firstFocusable = findFirstFocusable(listBox);
        if (firstFocusable) {
            brls::sync([firstFocusable]() { brls::Application::giveFocus(firstFocusable); });
        }
        return frame;
    }

private:
    std::function<void(AutobuildImportTarget)> onPicked_;
    // Tells thumbnails still loading that this screen has closed.
    std::shared_ptr<bool> aliveFlag_ = std::make_shared<bool>(true);
};

}  // namespace

void pushAutobuildSlotPicker(std::function<void(AutobuildImportTarget)> onPicked) {
    brls::Application::pushActivity(new AutobuildSlotPickerActivity(std::move(onPicked)),
                                    brls::TransitionAnimation::FADE);
}

}  // namespace totk::ui
