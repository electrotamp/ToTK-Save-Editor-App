#pragma once

#include <borealis.hpp>
#include <cstddef>
#include <string>

namespace totk::save_editor {

// Edit page for weapons, shields and bows.
class EquipmentEditActivity : public brls::Activity {
public:
    EquipmentEditActivity(std::string category, size_t index);

    brls::View* createContentView() override;

private:
    std::string category_;
    size_t index_;

    brls::Image* headerIcon_ = nullptr;
    brls::Label* headerName_ = nullptr;
    brls::Label* headerSubtitle_ = nullptr;
    brls::Image* headerFuseIcon_ = nullptr;
    brls::Label* headerFuseLabel_ = nullptr;
    brls::DetailCell* fuseCell_ = nullptr;

    void refreshHeader();
    void confirmDelete();
    void openFusePicker();
};

}  // namespace totk::save_editor
