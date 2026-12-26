#pragma once

#include <borealis.hpp>
#include <functional>
#include <string>
#include <vector>

namespace totk {
struct ItemEntry;
}

namespace totk::save_editor {

// Icon grid for choosing an item, from one category or from a mixed list such as fuse materials.
class ItemPickerActivity : public brls::Activity {
public:
    static ItemPickerActivity* forCategory(std::string category, std::string title,
                                           std::function<void(const std::string& id)> onSelected);
    static ItemPickerActivity* forMixedGrid(std::string title, std::vector<totk::ItemEntry> items,
                                            std::function<void(const std::string& id)> onSelected);

    brls::View* createContentView() override;
    void willDisappear(bool resetState = false) override;
    ~ItemPickerActivity() override;

private:
    ItemPickerActivity(std::string title, std::string category, std::vector<totk::ItemEntry> items,
                       std::function<void(const std::string& id)> onSelected);

    std::string title_;
    std::string category_;                    // empty for a mixed list
    std::vector<totk::ItemEntry> baseItems_;  // everything that can be chosen
    std::vector<totk::ItemEntry> items_;      // what matches the search, sorted
    std::function<void(const std::string& id)> onSelected_;

    std::string searchQuery_;

    brls::View* buildIconGrid();
    void populateGrid(brls::Box* content);
    void rebuildGrid();
    void applyFilterAndSort();
    void openSearchKeyboard();
    void refreshHintText();
    void updateClearSearchAction();
    void selectItem(const std::string& id);
    void updateDetailForIndex(size_t index);

    brls::Image* detailIcon_ = nullptr;
    brls::Label* detailName_ = nullptr;
    brls::Label* detailSubtitle_ = nullptr;
    brls::Label* detailHint_ = nullptr;
    brls::Label* hintLabel_ = nullptr;
    brls::Box* searchBar_ = nullptr;
    brls::Label* searchBarLabel_ = nullptr;
    brls::AppletFrame* frame_ = nullptr;
    brls::ActionIdentifier clearSearchActionId_ = 0;
    bool clearSearchRegistered_ = false;
    brls::Box* gridContent_ = nullptr;
    std::vector<brls::View*> tiles_;
    brls::Event<brls::View*>::Subscription focusSubscription_;
    bool focusSubscribed_ = false;
};

}  // namespace totk::save_editor
