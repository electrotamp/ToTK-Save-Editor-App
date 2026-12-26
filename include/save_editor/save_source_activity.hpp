#pragma once

#include <borealis.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace totk::save_editor {

// Chooses where saves come from: a console user, or a folder or progress.sav on the SD card. The
// start screen notices the change through AppState::saveSourceRevision().
class SaveSourceActivity : public brls::Activity {
public:
    brls::View* createContentView() override;
    void onContentAvailable() override;

private:
    struct Row {
        std::string title;
        std::string detail;
        std::function<void()> onSelect;
        std::string heading;  // shown above this row, if any
    };

    void showSources();
    void showDirectory(const std::string& path);
    void showRows(const std::string& caption, const std::vector<Row>& rows);
    void goBack();
    // Runs next frame, if this screen still exists. Actions replace the rows they were started from.
    void defer(std::function<void()> action);

    std::string directory_;    // empty on the first page
    std::string browseStart_;  // B from here goes back to the first page
    bool closing_ = false;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

    brls::Label* captionLabel_ = nullptr;
    brls::ScrollingFrame* scroll_ = nullptr;
    brls::Box* list_ = nullptr;
};

}  // namespace totk::save_editor
