#pragma once

#include <borealis.hpp>
#include <cstddef>
#include <string>

namespace totk::save_editor {

// Edit page for armor, stackable items and horses.
class PouchEditActivity : public brls::Activity {
public:
    PouchEditActivity(std::string category, size_t index);

    brls::View* createContentView() override;

private:
    std::string category_;
    size_t index_;

    brls::Image* headerIcon_ = nullptr;
    brls::Label* headerName_ = nullptr;
    brls::Label* headerSubtitle_ = nullptr;

    void refreshHeader();
    void confirmDelete();
};

}  // namespace totk::save_editor
