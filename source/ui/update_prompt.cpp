#include "ui/update_prompt.hpp"

#include "app/app_state.hpp"
#include "net/update_client.hpp"
#include "platform/update_install.h"
#include "util/totk_log.hpp"

#include <borealis.hpp>

#include <memory>

#include <switch.h>

namespace totk::ui {

namespace {

bool envCanRestart() {
    return envHasNextLoad();
}

using totk::net::UpdateDownload;

void showMessage(const std::string& text) {
    auto* dialog = new brls::Dialog(text);
    dialog->addButton("OK", []() {});
    dialog->open();
}

void showUpdateReady(const std::string& version) {
    // The swap itself happens as the app exits, whenever that is.
    totk_update_schedule(/*restart=*/false);
    if (totk::AppState::instance().editor().hasUnsavedChanges()) {
        showMessage("Update v" + version +
                    " is ready. You have unsaved changes, so save them first. The update installs "
                    "when you exit the app.");
        return;
    }
    if (!envCanRestart()) {
        showMessage("Update v" + version + " is ready. It installs when you exit the app.");
        return;
    }
    auto* dialog = new brls::Dialog("Update v" + version +
                                    " is ready. Restart the app to use it now, or it installs when you close the app.");
    dialog->addButton("Restart app", []() {
        totk_update_schedule(/*restart=*/true);
        brls::Application::quit();
    });
    dialog->addButton("Later", []() {});
    dialog->open();
}

struct ProgressDialog {
    brls::Dialog* dialog = nullptr;  // null once closed
    brls::Label* label = nullptr;
    std::string version;
};

void followDownload(const std::shared_ptr<ProgressDialog>& progress) {
    const auto state = UpdateDownload::state();
    if (state == UpdateDownload::State::Downloading || state == UpdateDownload::State::Checking) {
        if (progress->dialog) {
            progress->label->setText(state == UpdateDownload::State::Checking
                                         ? "Checking the update..."
                                         : "Downloading update v" + progress->version + "... " +
                                               std::to_string(UpdateDownload::percent()) + "%");
        }
        brls::delay(250, [progress]() { followDownload(progress); });
        return;
    }
    const auto finish = [state, version = progress->version]() {
        if (state == UpdateDownload::State::Ready) showUpdateReady(version);
        if (state == UpdateDownload::State::Failed) showMessage(UpdateDownload::error());
        if (state == UpdateDownload::State::Cancelled)
            brls::Application::notify("Update cancelled. Nothing was changed.");
    };
    if (progress->dialog) {
        brls::Dialog* dialog = progress->dialog;
        progress->dialog = nullptr;
        dialog->close(finish);
    } else {
        finish();
    }
}

void beginDownload(const totk::net::UpdateInfo& info) {
    auto progress = std::make_shared<ProgressDialog>();
    progress->version = info.version;
    progress->label = new brls::Label();
    progress->label->setText("Downloading update v" + info.version + "... 0%");
    progress->label->setFontSize(24);
    progress->label->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    auto* box = new brls::Box();
    box->addView(progress->label);
    box->setAlignItems(brls::AlignItems::CENTER);
    box->setJustifyContent(brls::JustifyContent::CENTER);
    box->setPadding(50, 40, 50, 40);
    progress->label->setWidth(560);
    progress->dialog = new brls::Dialog(box);
    progress->dialog->setCancelable(false);  // only the Cancel button closes it
    progress->dialog->addButton("Cancel", [progress]() {
        progress->dialog = nullptr;
        UpdateDownload::cancel();
    });
    progress->dialog->open();
    UpdateDownload::begin(info);
    followDownload(progress);
}

void showUpdateAvailableDialog(const totk::net::UpdateInfo& info) {
    const std::string prompt = "A new version is available: v" + info.version + " (you have v" +
                               totk::net::currentVersionString() + "). Update now?";
    auto* dialog = new brls::Dialog(prompt);
    dialog->addButton("Yes", [info]() { beginDownload(info); });
    dialog->addButton("No", []() {});
    dialog->addButton("Don't ask again", []() {
        totk::net::setAutoCheckEnabled(false);
        brls::Application::notify("Won't check automatically anymore. You can still check from the About tab.");
    });
    dialog->open();
}

}  // namespace

void checkForUpdatesAsync(bool announceResult) {
    if (totk_update_scheduled()) {
        if (announceResult) brls::Application::notify("An update is ready. It installs when you exit the app.");
        return;
    }
    brls::async([announceResult]() {
        totk::net::UpdateInfo info;
        std::string error;
        const bool ok = totk::net::fetchLatestRelease(info, error);
        brls::sync([ok, error, info, announceResult]() {
            if (!ok) {
                TOTK_LOG("updater: check failed: %s", error.c_str());
                if (announceResult) brls::Application::notify("Could not check for updates: " + error);
                return;
            }
            if (!totk::net::isNewerVersion(info.version, totk::net::currentVersionString())) {
                TOTK_LOG("updater: up to date (current=%s latest=%s)", totk::net::currentVersionString().c_str(),
                         info.version.c_str());
                if (announceResult) {
                    brls::Application::notify("You're on the latest version (v" + totk::net::currentVersionString() +
                                              ").");
                }
                return;
            }
            showUpdateAvailableDialog(info);
        });
    });
}

}  // namespace totk::ui
