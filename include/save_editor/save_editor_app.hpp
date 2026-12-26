#pragma once

#include <borealis.hpp>

#include <string>
#include <vector>

#include "save/save_editor.hpp"

namespace totk::save_editor {

class GlowPanel;

// Start screen: the save slots on the right, details of the focused one on the left. The details
// need the whole save to be read, so they are collected once per slot, one slot per frame, instead
// of on every focus change.
class PickerActivity : public brls::Activity {
public:
    brls::View* createContentView() override;
    void onContentAvailable() override;
    void onResume() override;
    void willDisappear(bool resetState = false) override;
    ~PickerActivity() override;

private:
    struct PendingThumbnail {
        brls::Image* image = nullptr;
        std::string captionPath;
    };

    struct SlotDetail {
        bool loaded = false;
        std::string playtime;
        uint32_t maxHearts = 0;
        uint32_t maxStamina = 0;
        uint32_t rupees = 0;
        float maxBattery = 0.0f;
        int korokDone = 0;
        int korokTotal = 0;
        int shrineDone = 0;
        int shrineTotal = 0;
        int lightrootDone = 0;
        int lightrootTotal = 0;
    };

    brls::Box* slotList_ = nullptr;
    brls::Box* sourceRow_ = nullptr;  // whose saves these are
    brls::Label* sourceLabel_ = nullptr;
    uint32_t listGeneration_ = 0;       // changes on every list rebuild
    unsigned shownSourceRevision_ = 0;  // the source the list was built for
    std::vector<PendingThumbnail> pendingThumbnails_;
    std::vector<totk::SaveSlotInfo> slots_;
    std::vector<brls::View*> slotRows_;
    std::vector<SlotDetail> slotDetails_;

    GlowPanel* detailPanel_ = nullptr;
    brls::Image* detailThumb_ = nullptr;
    brls::Label* detailNameLabel_ = nullptr;
    brls::Label* detailDateLabel_ = nullptr;
    brls::Label* detailAutosaveLabel_ = nullptr;
    brls::Label* detailPlaytimeLabel_ = nullptr;
    brls::Box* detailHeartsRow_ = nullptr;
    brls::Box* detailStaminaRow_ = nullptr;
    brls::Label* detailRupeesLabel_ = nullptr;
    brls::Label* detailBatteryLabel_ = nullptr;
    brls::Label* detailKorokLabel_ = nullptr;
    brls::Label* detailShrineLabel_ = nullptr;
    brls::Label* detailLightrootLabel_ = nullptr;
    size_t detailLoadedIndex_ = static_cast<size_t>(-1);
    brls::Event<brls::View*>::Subscription focusSubscription_;
    bool focusSubscribed_ = false;

    void populateSlots();
    brls::Box* makeSlotRow(const totk::SaveSlotInfo& slot);
    void deferLoadThumbnails(size_t index, uint32_t generation);
    void updateDetailPanel(size_t index);
    void clearDetailPanel();
    void computeSlotDetail(size_t index);
    void deferPrecomputeDetails(size_t index, uint32_t generation);
};

}  // namespace totk::save_editor
