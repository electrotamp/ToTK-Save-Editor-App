#pragma once

#include <string>

#include <borealis.hpp>

#include "util/file_text.hpp"

namespace totk::ui {

// SD card browser for ".cai" blueprints.
class AutobuildImportActivity : public brls::Activity {
public:
    explicit AutobuildImportActivity(std::string startDirectory);

    brls::View* createContentView() override;

private:
    void openDirectory(const std::string& path);
    void openEntry(const totk::FileBrowserEntry& entry);
    void importFile(const std::string& fullPath);

    std::string currentDirectory_;
    brls::ScrollingFrame* listFrame_ = nullptr;
    brls::Box* listBox_ = nullptr;
    brls::Label* pathLabel_ = nullptr;
};

void pushAutobuildImportActivity();

}  // namespace totk::ui
