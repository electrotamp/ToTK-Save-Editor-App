#pragma once

#include <string>
#include <vector>

#include "save/save_editor.hpp"

namespace totk {

class AppState {
public:
    static AppState& instance();

    SaveEditor& editor() { return editor_; }
    const SaveEditor& editor() const { return editor_; }

    std::string saveRoot() const { return saveRoot_; }

    std::string currentSavePath() const { return currentSavePath_; }
    void setCurrentSavePath(const std::string& path) { currentSavePath_ = path; }

    void preloadSaveSlots();

    // Point the save list at another place and close the open save. `label` is the name shown for
    // it.
    void openSaveFolder(const std::string& root, const std::string& label);
    void openSaveFile(const std::string& progressPath);

    const std::string& saveSourceLabel() const { return saveSourceLabel_; }
    // Changes whenever the source does, so the picker knows to rebuild.
    unsigned saveSourceRevision() const { return saveSourceRevision_; }

    // The game's thumbnail cache only matches its own first save file.
    bool consoleThumbnailsApply() const;
    const std::vector<SaveSlotInfo>& preloadedSaveSlots() const { return preloadedSlots_; }

private:
    AppState() = default;
    void closeCurrentSave();
    SaveEditor editor_;
    std::string saveRoot_;
    std::string currentSavePath_;
    std::string saveSourceLabel_;
    unsigned saveSourceRevision_ = 0;
    std::vector<SaveSlotInfo> preloadedSlots_;
};

}  // namespace totk
