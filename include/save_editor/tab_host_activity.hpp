#pragma once

#include <borealis.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace totk::ui {
class BoundedNumericCell;
}

namespace totk::save_editor {

// Hosts every tab of the editor. It stays open for the whole session: switching tabs only rebuilds
// contentRoot_, so the animated background never restarts.
class TabHostActivity : public brls::Activity {
public:
    explicit TabHostActivity(std::string initialTabId);

    brls::View* createContentView() override;
    void onContentAvailable() override;
    void onResume() override;
    void willDisappear(bool resetState = false) override;
    ~TabHostActivity() override;

private:
    std::string initialTabId_;
    std::string currentTabId_;

    brls::Box* root_ = nullptr;
    brls::Box* contentRoot_ = nullptr;  // rebuilt on every tab switch

    // Replaces the frame's left-aligned title, which would cover the logo in the wallpaper.
    brls::Label* tabTitleLabel_ = nullptr;

    std::vector<brls::View*> tiles_;
    brls::Image* headerIcon_ = nullptr;
    brls::Label* headerName_ = nullptr;
    brls::Label* headerSubtitle_ = nullptr;
    brls::Image* headerFuseIcon_ = nullptr;
    brls::Label* headerFuseLabel_ = nullptr;  // weapon and shield tabs only

    brls::Label* versionLabel_ = nullptr;
    brls::Label* playtimeLabel_ = nullptr;
    brls::Label* mapPinsLabel_ = nullptr;
    totk::ui::BoundedNumericCell* rupeesCell_ = nullptr;
    brls::SelectorCell* heartsCell_ = nullptr;
    brls::SelectorCell* staminaCell_ = nullptr;
    brls::SelectorCell* batteryCell_ = nullptr;
    totk::ui::BoundedNumericCell* ponyCell_ = nullptr;
    totk::ui::BoundedNumericCell* pouchWeaponsCell_ = nullptr;
    totk::ui::BoundedNumericCell* pouchBowsCell_ = nullptr;
    totk::ui::BoundedNumericCell* pouchShieldsCell_ = nullptr;
    totk::ui::BoundedNumericCell* posXCell_ = nullptr;
    totk::ui::BoundedNumericCell* posYCell_ = nullptr;
    totk::ui::BoundedNumericCell* posZCell_ = nullptr;

    brls::Event<brls::View*>::Subscription focusSubscription_;
    bool focusSubscribed_ = false;

    // Changes on every switch, so queued callbacks can tell that their views are gone.
    uint32_t buildGeneration_ = 0;

    // Kept so they can be unregistered: registerAction() replaces a button's action but never
    // removes one, and not every tab has an Add button or a neighbor on both sides.
    brls::ActionIdentifier addActionId_ = 0;
    bool addActionRegistered_ = false;
    brls::ActionIdentifier prevActionId_ = 0;
    bool prevActionRegistered_ = false;
    brls::ActionIdentifier nextActionId_ = 0;
    bool nextActionRegistered_ = false;

    void switchToTab(const std::string& tabId);
    void wireFrameChrome(const std::string& tabId);
    void setAddAction(bool enabled, const std::string& label, brls::ActionListener listener);
    void setNeighborActions(const std::string& tabId);

    // Subscribes once; the callback looks up the current tab itself.
    void ensureGridFocusSubscription();

    void buildEquipmentGrid(const std::string& category);
    void updateEquipmentHeader(size_t index);
    void openEquipmentAddPicker(const std::string& category);

    void buildPouchGrid(const std::string& category);
    void updatePouchHeader(size_t index);
    void openPouchAddPicker(const std::string& category);
    size_t pouchItemCount(const std::string& category) const;
    size_t pouchCapacity(const std::string& category) const;
    bool pouchAddItem(const std::string& category, const std::string& id);

    void buildStatsForm();
    void refreshStatsFromSave();
    void applyStatsToSave();

    void buildAutobuildTab();

    void buildCreditsTab();
};

// Opens the editor on the given tab.
void openTabHost(const std::string& initialTabId);

}  // namespace totk::save_editor
