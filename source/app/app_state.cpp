#include "app/app_state.hpp"

#include "platform/switch_save_mount.hpp"

namespace totk {

AppState& AppState::instance() {
    static AppState state;
    return state;
}

void AppState::preloadSaveSlots() {
    if (!SwitchSaveMount::isMounted()) {
        SwitchSaveMount::initialize();
        if (SwitchSaveMount::isMounted()) {
            saveRoot_ = SwitchSaveMount::saveRoot();
            saveSourceLabel_ = SwitchSaveMount::mountedUserName();
        }
    }

    preloadedSlots_ = SaveEditor::scanSaveDirectory(saveRoot_);
}

void AppState::closeCurrentSave() {
    editor_.unload();
    currentSavePath_.clear();
    ++saveSourceRevision_;
}

void AppState::openSaveFolder(const std::string& root, const std::string& label) {
    closeCurrentSave();
    saveRoot_ = root;
    saveSourceLabel_ = label;
    preloadedSlots_ = SaveEditor::scanSaveDirectory(saveRoot_);
}

void AppState::openSaveFile(const std::string& progressPath) {
    closeCurrentSave();
    saveRoot_.clear();
    saveSourceLabel_ = progressPath;
    preloadedSlots_ = {SaveEditor::describeSaveFile(progressPath)};
}

bool AppState::consoleThumbnailsApply() const {
    return currentSavePath_.rfind("totk:/slot_", 0) == 0;
}

}  // namespace totk
