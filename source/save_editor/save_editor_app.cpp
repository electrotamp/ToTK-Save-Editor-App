#include "save_editor/save_editor_app.hpp"

#include "app/app_state.hpp"
#include "save_editor/glow_panel.hpp"
#include "save_editor/heart_icon.hpp"
#include "save_editor/save_editor_stats.hpp"
#include "save_editor/save_source_activity.hpp"
#include "save_editor/tab_host_activity.hpp"
#include "save/caption_parser.hpp"
#include "save/completism_data.hpp"
#include "save/save_editor.hpp"
#include "ui/theme_import_activity.hpp"
#include "ui/zonai_wisp_overlay.hpp"
#include "util/icon_atlas.hpp"
#include "util/image_loader.hpp"
#include "util/totk_log.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/core/touch/tap_gesture.hpp>

#include <algorithm>

#include "platform/switch_save_mount.hpp"

namespace totk::save_editor {

namespace {

// The slot list gets the width left over by the detail panel. Rows need the exact pixel width too,
// since percentages don't resolve properly inside a ScrollingFrame.
constexpr float kDetailPanelWidth = 460.0f;
constexpr float kSlotListWidth = 1264.0f - 40.0f - kDetailPanelWidth - 24.0f;

void wireVerticalFocus(const std::vector<brls::View*>& rows) {
    for (size_t i = 0; i < rows.size(); ++i) {
        brls::View* row = rows[i];
        if (i > 0) {
            row->setCustomNavigationRoute(brls::FocusDirection::UP, rows[i - 1]);
        } else {
            row->setCustomNavigationRoute(brls::FocusDirection::UP, row);
        }
        if (i + 1 < rows.size()) {
            row->setCustomNavigationRoute(brls::FocusDirection::DOWN, rows[i + 1]);
        } else {
            row->setCustomNavigationRoute(brls::FocusDirection::DOWN, row);
        }
    }
}

// Adds a caption and value row, and returns the value's label.
brls::Label* addStatRow(brls::Box* parent, const std::string& caption) {
    auto* row = new brls::Box();
    row->setAxis(brls::Axis::ROW);
    row->setAlignItems(brls::AlignItems::CENTER);
    row->setWidthPercentage(100);
    row->setMarginBottom(6.0f);
    row->setFocusable(false);

    auto* label = new brls::Label();
    label->setFocusable(false);
    label->setFontSize(14);
    label->setTextColor(nvgRGB(160, 170, 168));
    label->setText(caption);
    label->setGrow(1.0f);
    row->addView(label);

    auto* value = new brls::Label();
    value->setFocusable(false);
    value->setFontSize(14);
    value->setHorizontalAlign(brls::HorizontalAlign::RIGHT);
    row->addView(value);

    parent->addView(row);
    return value;
}

std::string formatThousands(uint32_t value) {
    std::string digits = std::to_string(value);
    for (int pos = static_cast<int>(digits.size()) - 3; pos > 0; pos -= 3) {
        digits.insert(static_cast<size_t>(pos), ",");
    }
    return digits;
}

}  // namespace

brls::View* PickerActivity::createContentView() {
    auto* root = new brls::Box();
    root->setAxis(brls::Axis::ROW);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setGrow(1.0f);
    root->setFocusable(false);
    root->setPadding(12.0f, 40.0f, 28.0f, 40.0f);

    // Left: details of the focused slot
    detailPanel_ = new GlowPanel();
    detailPanel_->setAxis(brls::Axis::COLUMN);
    detailPanel_->setWidth(kDetailPanelWidth);
    detailPanel_->setHeightPercentage(100);
    detailPanel_->setShrink(0);
    detailPanel_->setMarginRight(24.0f);
    detailPanel_->setFocusable(false);
    detailPanel_->setPadding(16.0f);
    // Opaque, so the glow only shows outside the panel.
    detailPanel_->setBackgroundColor(nvgRGBA(10, 24, 26, 255));

    detailThumb_ = new brls::Image();
    detailThumb_->setFocusable(false);
    detailThumb_->setScalingType(brls::ImageScalingType::FILL);
    detailThumb_->setWidth(kDetailPanelWidth - 32.0f);
    detailThumb_->setHeight((kDetailPanelWidth - 32.0f) * 9.0f / 16.0f);
    detailThumb_->setCornerRadius(8.0f);
    detailThumb_->setMarginBottom(14.0f);
    detailPanel_->addView(detailThumb_);

    auto* slotRow = new brls::Box();
    slotRow->setAxis(brls::Axis::ROW);
    slotRow->setAlignItems(brls::AlignItems::CENTER);
    slotRow->setWidthPercentage(100);
    slotRow->setFocusable(false);

    detailNameLabel_ = new brls::Label();
    detailNameLabel_->setFocusable(false);
    detailNameLabel_->setFontSize(22);
    detailNameLabel_->setGrow(1.0f);
    slotRow->addView(detailNameLabel_);

    detailAutosaveLabel_ = new brls::Label();
    detailAutosaveLabel_->setFocusable(false);
    detailAutosaveLabel_->setFontSize(13);
    detailAutosaveLabel_->setTextColor(nvgRGB(0, 255, 204));
    slotRow->addView(detailAutosaveLabel_);
    detailPanel_->addView(slotRow);

    detailDateLabel_ = new brls::Label();
    detailDateLabel_->setFocusable(false);
    detailDateLabel_->setFontSize(14);
    detailDateLabel_->setTextColor(nvgRGB(160, 170, 168));
    detailDateLabel_->setMarginBottom(14.0f);
    detailPanel_->addView(detailDateLabel_);

    detailPlaytimeLabel_ = new brls::Label();
    detailPlaytimeLabel_->setFocusable(false);
    detailPlaytimeLabel_->setFontSize(16);
    detailPlaytimeLabel_->setTextColor(nvgRGB(200, 205, 204));
    detailPlaytimeLabel_->setMarginBottom(16.0f);
    detailPanel_->addView(detailPlaytimeLabel_);

    detailHeartsRow_ = new brls::Box();
    detailHeartsRow_->setAxis(brls::Axis::ROW);
    detailHeartsRow_->setFocusable(false);
    detailHeartsRow_->setMarginBottom(10.0f);
    detailPanel_->addView(detailHeartsRow_);

    detailStaminaRow_ = new brls::Box();
    detailStaminaRow_->setAxis(brls::Axis::ROW);
    detailStaminaRow_->setFocusable(false);
    detailStaminaRow_->setMarginBottom(18.0f);
    detailPanel_->addView(detailStaminaRow_);

    detailRupeesLabel_ = addStatRow(detailPanel_, "Rupees");
    detailBatteryLabel_ = addStatRow(detailPanel_, "Zonai Charge");
    detailKorokLabel_ = addStatRow(detailPanel_, "Korok Seeds");
    detailShrineLabel_ = addStatRow(detailPanel_, "Shrines");
    detailLightrootLabel_ = addStatRow(detailPanel_, "Lightroots");

    root->addView(detailPanel_);

    // Right: where the saves come from, above the slot list
    auto* right = new brls::Box();
    right->setAxis(brls::Axis::COLUMN);
    right->setWidth(kSlotListWidth);
    right->setHeightPercentage(100);
    right->setFocusable(false);

    // Never rebuilt, so it can hold the focus while the rows below are replaced or when there are no
    // saves.
    sourceRow_ = new brls::Box();
    sourceRow_->setAxis(brls::Axis::ROW);
    sourceRow_->setAlignItems(brls::AlignItems::CENTER);
    sourceRow_->setWidth(kSlotListWidth);
    sourceRow_->setHeight(48.0f);
    sourceRow_->setShrink(0);
    sourceRow_->setMarginBottom(12.0f);
    sourceRow_->setPadding(0.0f, 14.0f, 0.0f, 14.0f);
    sourceRow_->setCornerRadius(6.0f);
    sourceRow_->setBackgroundColor(nvgRGBA(255, 255, 255, 12));
    sourceRow_->setFocusable(true);

    sourceLabel_ = new brls::Label();
    sourceLabel_->setFocusable(false);
    sourceLabel_->setFontSize(16);
    sourceLabel_->setGrow(1.0f);
    sourceLabel_->setSingleLine(true);
    sourceRow_->addView(sourceLabel_);

    auto* changeLabel = new brls::Label();
    changeLabel->setFocusable(false);
    changeLabel->setFontSize(14);
    changeLabel->setTextColor(nvgRGB(0, 255, 204));
    changeLabel->setText("Change");
    sourceRow_->addView(changeLabel);

    const auto chooseSave = [](brls::View*) {
        brls::Application::pushActivity(new SaveSourceActivity(), brls::TransitionAnimation::NONE);
        return true;
    };
    sourceRow_->registerAction("Choose Save", brls::BUTTON_A, chooseSave);
    sourceRow_->addGestureRecognizer(new brls::TapGestureRecognizer(sourceRow_));
    right->addView(sourceRow_);

    auto* scroll = new brls::ScrollingFrame();
    scroll->setGrow(1.0f);
    scroll->setScrollingBehavior(brls::ScrollingBehavior::CENTERED);
    scroll->setFocusable(false);
    scroll->setWidth(kSlotListWidth);
    scroll->setAlignSelf(brls::AlignSelf::FLEX_START);

    slotList_ = new brls::Box();
    slotList_->setAxis(brls::Axis::COLUMN);
    slotList_->setWidthPercentage(100);
    slotList_->setFocusable(false);
    scroll->setContentView(slotList_);
    right->addView(scroll);
    root->addView(right);

    auto* frame = new brls::AppletFrame(root);
    // The logo in the wallpaper already shows the app's name.
    frame->setTitle("");
    frame->registerAction("Choose Save", brls::BUTTON_Y, chooseSave);
    frame->registerAction("Import Theme", brls::BUTTON_X, [](brls::View*) {
        totk::ui::pushThemeImportPicker([](bool, const std::string& message) { brls::Application::notify(message); });
        return true;
    });
    totk::ui::attachEditorBackground(frame);
    return frame;
}

void PickerActivity::populateSlots() {
    if (!slotList_) return;

    // Also runs when the save source changes. The new generation stops queued work that still refers
    // to the previous rows.
    const uint32_t generation = ++listGeneration_;
    shownSourceRevision_ = AppState::instance().saveSourceRevision();

    brls::Application::giveFocus(sourceRow_);  // off the rows about to be freed
    pendingThumbnails_.clear();
    slotRows_.clear();
    slotDetails_.clear();
    slotList_->clearViews();
    detailLoadedIndex_ = static_cast<size_t>(-1);

    const std::string source = AppState::instance().saveSourceLabel();
    sourceLabel_->setText(source.empty() ? "Choose a save" : source);

    slots_ = AppState::instance().preloadedSaveSlots();
    TOTK_LOG("editor: populateSlots slotList=%p slots=%zu", static_cast<void*>(slotList_), slots_.size());

    if (slots_.empty()) {
        auto* empty = new brls::Label();
        std::string message = "No saves found.";
        if (!SwitchSaveMount::isMounted()) {
            message += "\n\n" + SwitchSaveMount::lastError();
        }
        TOTK_LOG("editor: populateSlots empty, mounted=%d error=%s", SwitchSaveMount::isMounted() ? 1 : 0,
                 SwitchSaveMount::lastError().c_str());
        empty->setText(message);
        slotList_->addView(empty);
        sourceRow_->setCustomNavigationRoute(brls::FocusDirection::DOWN, sourceRow_);
        clearDetailPanel();
        return;
    }

    // Headings only when there are two save files to tell apart.
    const bool hasSecondFile = slots_.back().saveFile == 2;
    slotRows_.reserve(slots_.size());
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (hasSecondFile && (i == 0 || slots_[i].saveFile != slots_[i - 1].saveFile)) {
            auto* heading = new brls::Label();
            heading->setFocusable(false);
            heading->setFontSize(15);
            heading->setTextColor(nvgRGB(0, 255, 204));
            heading->setText(slots_[i].saveFile == 2 ? "Save file 2 (Switch 2 Edition)" : "Save file 1");
            heading->setMarginTop(i == 0 ? 0.0f : 8.0f);
            heading->setMarginBottom(8.0f);
            slotList_->addView(heading);
        }
        brls::Box* row = makeSlotRow(slots_[i]);
        slotList_->addView(row);
        slotRows_.push_back(row);
    }
    wireVerticalFocus(slotRows_);
    slotRows_.front()->setCustomNavigationRoute(brls::FocusDirection::UP, sourceRow_);
    sourceRow_->setCustomNavigationRoute(brls::FocusDirection::DOWN, slotRows_.front());

    TOTK_LOG("editor: picker ready slots=%zu", slots_.size());

    if (!pendingThumbnails_.empty()) {
        brls::sync([this, generation]() { deferLoadThumbnails(0, generation); });
    }

    if (!focusSubscribed_) {
        focusSubscribed_ = true;
        focusSubscription_ = brls::Application::getGlobalFocusChangeEvent()->subscribe([this](brls::View* view) {
            for (size_t i = 0; i < slotRows_.size(); ++i) {
                if (slotRows_[i] == view) {
                    updateDetailPanel(i);
                    return;
                }
            }
        });
    }

    // The first slot is shown right away. The others are read one per frame, so moving through the
    // list never has to wait for a save to load.
    slotDetails_.assign(slots_.size(), SlotDetail{});
    computeSlotDetail(0);
    updateDetailPanel(0);
    if (slots_.size() > 1) {
        brls::sync([this, generation]() { deferPrecomputeDetails(1, generation); });
    }
}

void PickerActivity::computeSlotDetail(size_t index) {
    if (index >= slots_.size() || index >= slotDetails_.size()) return;
    SlotDetail& detail = slotDetails_[index];
    const auto& slot = slots_[index];

    totk::SaveEditor editor;
    detail.loaded = !slot.progressPath.empty() && editor.loadProgress(slot.progressPath);
    if (!detail.loaded) return;

    const auto& stats = editor.stats();
    detail.playtime = stats.playtime;
    detail.maxHearts = stats.maxHearts;
    detail.maxStamina = stats.maxStamina;
    detail.rupees = stats.rupees;
    detail.maxBattery = stats.maxBattery;

    detail.korokDone = editor.countCompletedHashes("koroks_hidden") + editor.countCompletedHashes("koroks_carry");
    detail.korokTotal = static_cast<int>(totk::CompletismData::instance().hashesFor("koroks_hidden").size() +
                                         totk::CompletismData::instance().hashesFor("koroks_carry").size());
    detail.shrineDone = editor.countCompletedHashes("shrines_found");
    detail.shrineTotal = static_cast<int>(totk::CompletismData::instance().hashesFor("shrines_found").size());
    detail.lightrootDone = editor.countCompletedHashes("lightroots_found");
    detail.lightrootTotal = static_cast<int>(totk::CompletismData::instance().hashesFor("lightroots_found").size());

    TOTK_LOG("editor: slot detail computed slot=%d koroks=%d/%d shrines=%d/%d lightroots=%d/%d", slot.slotIndex,
             detail.korokDone, detail.korokTotal, detail.shrineDone, detail.shrineTotal, detail.lightrootDone,
             detail.lightrootTotal);
}

void PickerActivity::deferPrecomputeDetails(size_t index, uint32_t generation) {
    if (generation != listGeneration_ || index >= slots_.size()) return;
    computeSlotDetail(index);
    const size_t next = index + 1;
    if (next < slots_.size()) {
        brls::sync([this, next, generation]() { deferPrecomputeDetails(next, generation); });
    } else {
        TOTK_LOG("editor: slot detail precompute done slots=%zu", slots_.size());
    }
}

void PickerActivity::clearDetailPanel() {
    detailNameLabel_->setText("No save selected");
    detailDateLabel_->setText("");
    detailAutosaveLabel_->setText("");
    detailThumb_->clear();
    detailPlaytimeLabel_->setText("--:--:--");
    detailHeartsRow_->clearViews();
    detailStaminaRow_->clearViews();
    for (brls::Label* label :
         {detailRupeesLabel_, detailBatteryLabel_, detailKorokLabel_, detailShrineLabel_, detailLightrootLabel_}) {
        label->setText("--");
    }
}

void PickerActivity::updateDetailPanel(size_t index) {
    if (index >= slots_.size() || detailLoadedIndex_ == index) return;
    detailLoadedIndex_ = index;
    const auto& slot = slots_[index];

    if (detailNameLabel_) {
        detailNameLabel_->setText(!slot.locationName.empty() ? slot.locationName
                                                             : "Slot " + std::to_string(slot.slotIndex));
    }
    if (detailDateLabel_) {
        detailDateLabel_->setText(slot.hasCaption ? slot.formattedDate : "Save time unavailable");
    }
    if (detailAutosaveLabel_) {
        detailAutosaveLabel_->setText(slot.autosave ? "AUTOSAVE" : "MANUAL SAVE");
    }

    if (detailThumb_) {
        detailThumb_->clear();
        if (slot.hasCaption && !slot.captionPath.empty()) {
            totk::CaptionMetadata caption;
            if (totk::CaptionParser::loadFromFile(slot.captionPath, caption, /*includeThumbnail=*/true)) {
                totk::loadJpegFromMem(detailThumb_, caption.thumbnailJpeg);
            }
        }
    }

    // These come from the cache filled by deferPrecomputeDetails(), and read "--" until it reaches
    // this slot.
    const bool haveDetail = index < slotDetails_.size();
    const SlotDetail emptyDetail{};
    const SlotDetail& detail = haveDetail ? slotDetails_[index] : emptyDetail;
    const bool loaded = detail.loaded;

    if (detailPlaytimeLabel_) {
        detailPlaytimeLabel_->setText(loaded ? detail.playtime : "--:--:--");
    }

    if (detailHeartsRow_) {
        detailHeartsRow_->clearViews();
        // maxHearts counts quarter hearts. The preview shows up to 10 hearts.
        constexpr int kHeartCount = 10;
        const int hearts = loaded ? std::min(kHeartCount, static_cast<int>(detail.maxHearts / 4)) : 0;
        for (int i = 0; i < kHeartCount; ++i) {
            auto* heart = new HeartIcon();
            heart->setWidth(16.0f);
            heart->setHeight(16.0f);
            heart->setMarginRight(3.0f);
            heart->setFilled(i < hearts);
            detailHeartsRow_->addView(heart);
        }
    }

    if (detailStaminaRow_) {
        detailStaminaRow_->clearViews();
        // Three wheels of five segments, the same steps as the stamina choices on the Stats tab. The
        // last choice, infinite, shows as full.
        constexpr int kStaminaSegments = 15;
        int filled = 0;
        if (loaded) {
            const int segIndex = staminaWheelSegmentIndex(detail.maxStamina);
            filled = std::min(kStaminaSegments, 5 + segIndex);
        }
        for (int i = 0; i < kStaminaSegments; ++i) {
            auto* seg = new brls::Box();
            seg->setWidth(11.0f);
            seg->setHeight(10.0f);
            seg->setMarginRight(2.0f);
            // A wider gap between wheels.
            if ((i + 1) % 5 == 0 && i + 1 != kStaminaSegments) seg->setMarginRight(6.0f);
            seg->setCornerRadius(2.0f);
            seg->setFocusable(false);
            seg->setBackgroundColor(i < filled ? nvgRGB(0, 230, 180) : nvgRGBA(255, 255, 255, 30));
            detailStaminaRow_->addView(seg);
        }
    }

    if (detailRupeesLabel_) {
        detailRupeesLabel_->setText(loaded ? formatThousands(detail.rupees) : "--");
    }
    if (detailBatteryLabel_) {
        // 1000 units per energy cell.
        detailBatteryLabel_->setText(loaded ? std::to_string(static_cast<int>(detail.maxBattery / 1000.0f)) + " cells"
                                            : "--");
    }
    if (detailKorokLabel_) {
        detailKorokLabel_->setText(loaded ? std::to_string(detail.korokDone) + " / " + std::to_string(detail.korokTotal)
                                          : "--");
    }
    if (detailShrineLabel_) {
        detailShrineLabel_->setText(
            loaded ? std::to_string(detail.shrineDone) + " / " + std::to_string(detail.shrineTotal) : "--");
    }
    if (detailLightrootLabel_) {
        detailLightrootLabel_->setText(
            loaded ? std::to_string(detail.lightrootDone) + " / " + std::to_string(detail.lightrootTotal) : "--");
    }
}

brls::Box* PickerActivity::makeSlotRow(const totk::SaveSlotInfo& slot) {
    constexpr float kRowHeight = 64.0f;
    constexpr float kThumbWidth = 96.0f;

    auto* card = new brls::Box();
    card->setAxis(brls::Axis::ROW);
    card->setWidth(kSlotListWidth);
    card->setAlignSelf(brls::AlignSelf::FLEX_START);
    card->setHeight(kRowHeight);
    card->setAlignItems(brls::AlignItems::CENTER);
    card->setMarginBottom(10.0f);
    card->setFocusable(true);
    card->setCornerRadius(6.0f);
    card->setClipsToBounds(true);
    // Shown when the slot has no thumbnail.
    card->setBackgroundColor(nvgRGBA(255, 255, 255, 12));

    auto* thumbBox = new brls::Box();
    thumbBox->setWidth(kThumbWidth);
    thumbBox->setHeightPercentage(100);
    thumbBox->setShrink(0);
    thumbBox->setFocusable(false);
    thumbBox->setBackgroundColor(nvgRGBA(0, 0, 0, 90));
    card->addView(thumbBox);

    if (slot.hasCaption && !slot.captionPath.empty()) {
        auto* image = new brls::Image();
        image->setFocusable(false);
        image->setScalingType(brls::ImageScalingType::FILL);
        // In pixels: brls::Image replaces a percentage size with the texture's own once it loads.
        image->setWidth(kThumbWidth);
        image->setHeight(kRowHeight);
        thumbBox->addView(image);
        pendingThumbnails_.push_back({image, slot.captionPath});
    }

    auto* textColumn = new brls::Box();
    textColumn->setAxis(brls::Axis::COLUMN);
    textColumn->setGrow(1.0f);
    textColumn->setHeightPercentage(100);
    textColumn->setJustifyContent(brls::JustifyContent::CENTER);
    textColumn->setPadding(4.0f, 12.0f, 4.0f, 12.0f);
    textColumn->setFocusable(false);

    auto* slotLabel = new brls::Label();
    slotLabel->setFocusable(false);
    slotLabel->setText(!slot.locationName.empty() ? slot.locationName : "Slot " + std::to_string(slot.slotIndex));
    slotLabel->setFontSize(15);
    slotLabel->setTextColor(nvgRGB(0, 255, 204));
    textColumn->addView(slotLabel);

    auto* dateLabel = new brls::Label();
    dateLabel->setFocusable(false);
    dateLabel->setText(slot.hasCaption ? slot.formattedDate : "Save time unavailable");
    dateLabel->setFontSize(13);
    dateLabel->setTextColor(nvgRGB(180, 180, 180));
    textColumn->addView(dateLabel);

    auto* saveTypeLabel = new brls::Label();
    saveTypeLabel->setFocusable(false);
    saveTypeLabel->setText(slot.autosave ? "AUTOSAVE" : "MANUAL SAVE");
    saveTypeLabel->setFontSize(12);
    saveTypeLabel->setTextColor(nvgRGB(120, 200, 190));
    textColumn->addView(saveTypeLabel);

    card->addView(textColumn);

    card->registerAction("Open", brls::BUTTON_A, [slot](brls::View*) {
        const std::string path = slot.progressPath;
        TOTK_LOG("editor: slot pick slot_%d path=%s", slot.slotIndex, totk::savePathForLog(path).c_str());
        brls::Application::blockInputs(true);

        // Load on the main thread, next frame. Background tasks have a small stack and don't catch
        // exceptions.
        brls::sync([path]() {
            const bool loaded = AppState::instance().editor().loadProgress(path);

            brls::Application::unblockInputs();

            if (!loaded) {
                brls::Application::notify("Failed to load save");
                TOTK_LOG("editor: load failed %s", totk::savePathForLog(path).c_str());
                return;
            }

            AppState::instance().setCurrentSavePath(path);
            AppState::instance().editor().markUnchanged();

            if (!IconAtlas::instance().load()) {
                brls::Application::notify("Failed to load the item icons");
                return;
            }

            openTabHost("stats");
        });
        return true;
    });
    card->addGestureRecognizer(new brls::TapGestureRecognizer(card));

    return card;
}

void PickerActivity::deferLoadThumbnails(size_t index, uint32_t generation) {
    if (generation != listGeneration_ || index >= pendingThumbnails_.size()) return;

    const PendingThumbnail& pending = pendingThumbnails_[index];
    if (pending.image && !pending.captionPath.empty()) {
        totk::CaptionMetadata caption;
        if (totk::CaptionParser::loadFromFile(pending.captionPath, caption, /*includeThumbnail=*/true) &&
            !totk::loadJpegFromMem(pending.image, caption.thumbnailJpeg)) {
            TOTK_LOG("editor: slot thumb decode failed %s", totk::savePathForLog(pending.captionPath).c_str());
        }
    }

    // One image per frame keeps the list responsive while it fills.
    const size_t next = index + 1;
    if (next < pendingThumbnails_.size()) {
        brls::sync([this, next, generation]() { deferLoadThumbnails(next, generation); });
    }
}

void PickerActivity::onContentAvailable() {
    AppState::instance().preloadSaveSlots();
    populateSlots();
    brls::sync([this]() { brls::Application::giveFocus(sourceRow_); });
}

void PickerActivity::onResume() {
    if (!focusSubscribed_ && !slotRows_.empty()) {
        focusSubscribed_ = true;
        focusSubscription_ = brls::Application::getGlobalFocusChangeEvent()->subscribe([this](brls::View* view) {
            for (size_t i = 0; i < slotRows_.size(); ++i) {
                if (slotRows_[i] == view) {
                    updateDetailPanel(i);
                    return;
                }
            }
        });
    }

    // A different user or folder was chosen. Rebuild next frame, because popActivity() is about to
    // restore the focus to one of the current rows.
    if (shownSourceRevision_ != AppState::instance().saveSourceRevision()) {
        brls::sync([this]() {
            if (shownSourceRevision_ == AppState::instance().saveSourceRevision()) return;
            populateSlots();
            brls::Application::giveFocus(slotRows_.empty() ? sourceRow_ : slotRows_.front());
        });
        return;
    }

    // Read the shown slot again, since it may have been edited. Next frame, and only if this screen
    // is still on top, because reading a save takes a noticeable moment.
    if (detailLoadedIndex_ != static_cast<size_t>(-1)) {
        const size_t shown = detailLoadedIndex_;
        const uint32_t generation = listGeneration_;
        brls::sync([this, shown, generation]() {
            if (generation != listGeneration_) return;
            const auto stack = brls::Application::getActivitiesStack();
            if (stack.empty() || stack.back() != this) return;
            detailLoadedIndex_ = static_cast<size_t>(-1);
            computeSlotDetail(shown);
            updateDetailPanel(shown);
        });
    }
}

void PickerActivity::willDisappear(bool resetState) {
    // Unsubscribe before teardown, as in TabHostActivity.
    if (focusSubscribed_) {
        brls::Application::getGlobalFocusChangeEvent()->unsubscribe(focusSubscription_);
        focusSubscribed_ = false;
    }
    brls::Activity::willDisappear(resetState);
}

PickerActivity::~PickerActivity() {
    if (focusSubscribed_) {
        brls::Application::getGlobalFocusChangeEvent()->unsubscribe(focusSubscription_);
        focusSubscribed_ = false;
    }
}

}  // namespace totk::save_editor
