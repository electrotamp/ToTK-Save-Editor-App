#include "save_editor/save_source_activity.hpp"

#include "app/app_state.hpp"
#include "save/save_editor.hpp"
#include "ui/zonai_wisp_overlay.hpp"
#include "util/file_text.hpp"
#include "util/totk_log.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/touch/tap_gesture.hpp>

#include <algorithm>
#include <cctype>

#include "platform/switch_save_mount.hpp"
#include <sys/stat.h>

namespace totk::save_editor {

namespace {

constexpr const char* kSdRoot = "sdmc:/";
constexpr float kRowWidth = 1264.0f - 80.0f;

bool directoryExists(const char* path) {
    struct stat st{};
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

std::string lowercase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string parentDirectory(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    if (slash == std::string::npos) return kSdRoot;
    const std::string parent = path.substr(0, slash);
    return parent.empty() || parent.back() == ':' ? parent + "/" : parent;
}

}  // namespace

brls::View* SaveSourceActivity::createContentView() {
    auto* root = new brls::Box();
    root->setAxis(brls::Axis::COLUMN);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setGrow(1.0f);
    root->setPadding(12.0f, 40.0f, 28.0f, 40.0f);

    captionLabel_ = new brls::Label();
    captionLabel_->setFocusable(false);
    captionLabel_->setFontSize(15);
    captionLabel_->setTextColor(nvgRGB(180, 180, 180));
    captionLabel_->setMarginBottom(12.0f);
    root->addView(captionLabel_);

    scroll_ = new brls::ScrollingFrame();
    scroll_->setGrow(1.0f);
    scroll_->setWidth(kRowWidth);
    scroll_->setAlignSelf(brls::AlignSelf::FLEX_START);
    scroll_->setScrollingBehavior(brls::ScrollingBehavior::CENTERED);
    scroll_->setFocusable(false);

    list_ = new brls::Box();
    list_->setAxis(brls::Axis::COLUMN);
    list_->setWidthPercentage(100);
    list_->setFocusable(false);
    scroll_->setContentView(list_);
    root->addView(scroll_);

    root->registerAction("Back", brls::BUTTON_B, [this](brls::View*) {
        defer([this]() { goBack(); });
        return true;
    });

    auto* frame = new brls::AppletFrame(root);
    totk::ui::setCenteredHeaderTitle(frame, "Choose Save");
    totk::ui::attachEditorBackground(frame);
    return frame;
}

void SaveSourceActivity::onContentAvailable() {
    showSources();
}

void SaveSourceActivity::defer(std::function<void()> action) {
    const std::weak_ptr<bool> alive = alive_;
    brls::sync([this, alive, action]() {
        if (alive.expired() || closing_) return;
        action();
    });
}

void SaveSourceActivity::goBack() {
    if (!directory_.empty()) {
        if (directory_ == browseStart_ || directory_ == kSdRoot) {
            showSources();
        } else {
            showDirectory(parentDirectory(directory_));
        }
        return;
    }
    closing_ = true;
    brls::Application::popActivity(brls::TransitionAnimation::NONE);
}

void SaveSourceActivity::showSources() {
    directory_.clear();
    std::vector<Row> rows;

    const bool consoleIsSource = AppState::instance().saveRoot() == SwitchSaveMount::saveRoot();
    for (const SaveUser& user : SwitchSaveMount::listUsers()) {
        Row row;
        if (rows.empty()) row.heading = "Users on this console";
        row.title = user.name;
        row.detail = user.mounted && consoleIsSource ? "Open now" : "";
        row.onSelect = [this, user]() {
            if (!SwitchSaveMount::mountUser(user)) {
                brls::Application::notify("Could not open " + user.name + "'s save");
                // The previous save is mounted again if possible; close it if not.
                if (!SwitchSaveMount::isMounted()) AppState::instance().openSaveFolder("", "");
                return;
            }
            TOTK_LOG("save source: console user");
            AppState::instance().openSaveFolder(SwitchSaveMount::saveRoot(), user.name);
            closing_ = true;
            brls::Application::popActivity(brls::TransitionAnimation::NONE);
        };
        rows.push_back(std::move(row));
    }

    const size_t firstFolderRow = rows.size();
    const auto addFolder = [this, &rows](const std::string& title, const std::string& path) {
        rows.push_back({title, path,
                        [this, path]() {
                            browseStart_ = path;
                            showDirectory(path);
                        },
                        ""});
    };
    if (directoryExists("sdmc:/JKSV")) addFolder("JKSV backups", "sdmc:/JKSV");
    if (directoryExists("sdmc:/switch/Checkpoint/saves")) {
        addFolder("Checkpoint backups", "sdmc:/switch/Checkpoint/saves");
    }
    addFolder("Browse the SD card", kSdRoot);
    rows[firstFolderRow].heading = "SD card";

    showRows(firstFolderRow == 0
                 ? "No console user has a Tears of the Kingdom save. You can still open one from the SD card."
                 : "Choose whose save to edit, or open a backup from the SD card.",
             rows);
}

void SaveSourceActivity::showDirectory(const std::string& path) {
    directory_ = path;
    std::vector<Row> rows;

    if (SaveEditor::hasSaveSlots(path)) {
        rows.push_back({"Open the saves in this folder", "Edits are written back to this folder",
                        [this, path]() {
                            AppState::instance().openSaveFolder(path, path);
                            closing_ = true;
                            brls::Application::popActivity(brls::TransitionAnimation::NONE);
                        },
                        ""});
    }

    // Always present, so there is something to focus even in an empty folder.
    const bool atStart = path == browseStart_ || path == kSdRoot;
    rows.push_back({"Back", atStart ? "To the list of saves" : "Up one folder", [this]() { goBack(); }, ""});

    size_t zipFiles = 0;
    for (const auto& entry : totk::listDirectoryEntries(path, "")) {
        if (entry.name == "..") continue;
        if (entry.isDirectory) {
            const std::string folder = entry.fullPath;
            rows.push_back({entry.name + "/", "", [this, folder]() { showDirectory(folder); }, ""});
            continue;
        }
        const std::string name = lowercase(entry.name);
        const auto endsWith = [&name](const std::string& suffix) {
            return name.size() >= suffix.size() &&
                   name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
        };
        if (endsWith(".zip")) ++zipFiles;
        // Other .sav files in the folder aren't saves that can be opened.
        if (!endsWith(".sav") || !SaveEditor::looksLikeProgressSave(entry.fullPath)) continue;
        const std::string file = entry.fullPath;
        rows.push_back({entry.name, "Open just this save",
                        [this, file]() {
                            AppState::instance().openSaveFile(file);
                            closing_ = true;
                            brls::Application::popActivity(brls::TransitionAnimation::NONE);
                        },
                        ""});
    }

    showRows(zipFiles == 0 ? path : path + "\nZipped backups can't be opened directly. Unpack them first.", rows);
}

void SaveSourceActivity::showRows(const std::string& caption, const std::vector<Row>& rows) {
    captionLabel_->setText(caption);
    list_->clearViews();
    scroll_->setContentOffsetY(0, false);

    brls::View* first = nullptr;
    for (const Row& spec : rows) {
        if (!spec.heading.empty()) {
            auto* heading = new brls::Label();
            heading->setFocusable(false);
            heading->setFontSize(16);
            heading->setTextColor(nvgRGB(0, 255, 204));
            heading->setText(spec.heading);
            heading->setMarginTop(first ? 14.0f : 0.0f);
            heading->setMarginBottom(8.0f);
            list_->addView(heading);
        }

        auto* row = new brls::Box();
        row->setAxis(brls::Axis::ROW);
        row->setAlignItems(brls::AlignItems::CENTER);
        row->setWidth(kRowWidth);
        row->setHeight(56.0f);
        row->setMarginBottom(8.0f);
        row->setPadding(0.0f, 18.0f, 0.0f, 18.0f);
        row->setCornerRadius(6.0f);
        row->setBackgroundColor(nvgRGBA(255, 255, 255, 12));
        row->setFocusable(true);

        auto* title = new brls::Label();
        title->setFocusable(false);
        title->setFontSize(18);
        title->setGrow(1.0f);
        title->setSingleLine(true);
        title->setText(spec.title);
        row->addView(title);

        if (!spec.detail.empty()) {
            auto* detail = new brls::Label();
            detail->setFocusable(false);
            detail->setFontSize(14);
            detail->setTextColor(nvgRGB(160, 170, 168));
            detail->setText(spec.detail);
            row->addView(detail);
        }

        const auto onSelect = spec.onSelect;
        row->registerAction("Select", brls::BUTTON_A, [this, onSelect](brls::View*) {
            defer(onSelect);
            return true;
        });
        row->addGestureRecognizer(new brls::TapGestureRecognizer(row));
        list_->addView(row);
        if (!first) first = row;
    }

    // off the rows just removed
    brls::Application::giveFocus(first);
}

}  // namespace totk::save_editor
