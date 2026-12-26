#include <cstdlib>
#include <exception>

#include <borealis.hpp>
#include <borealis/core/cache_helper.hpp>

#include "glad/glad.h"

#include "net/http_client.hpp"
#include "net/update_client.hpp"
#include "platform/switch_save_mount.hpp"
#include "platform/update_install.h"
#include "save/completism_data.hpp"
#include "save_editor/save_editor_app.hpp"
#include "ui/editor_theme.hpp"
#include "ui/item_database.hpp"
#include "ui/update_prompt.hpp"
#include "ui/zonai_wisp_session.hpp"
#include "util/totk_log.hpp"

namespace {

constexpr size_t kMaxCachedTextures = 32;

// How long the app has to run before an update counts as a good one.
constexpr int kFramesUntilUpdateConfirmed = 180;

[[noreturn]] void logAndAbort() {
    try {
        if (auto current = std::current_exception()) {
            std::rethrow_exception(current);
        }
        TOTK_LOG("terminate: no active exception");
    } catch (const std::exception& ex) {
        TOTK_LOG("terminate: %s", ex.what());
    } catch (...) {
        TOTK_LOG("terminate: unknown exception");
    }
    std::abort();
}

void loadGameData() {
    totk::ItemDatabase::instance().loadFromRomfs();

    // Completion counts and map pins read these hash groups; without them they
    // would silently show nothing.
    auto& completism = totk::CompletismData::instance();
    const bool loaded = completism.loadFromRomfs();
    TOTK_LOG(
        "editor: completism loaded=%d shrines_status=%zu lightroots_status=%zu koroks_hidden=%zu "
        "koroks_carry=%zu",
        loaded ? 1 : 0, completism.hashesFor("shrines_status").size(), completism.hashesFor("lightroots_status").size(),
        completism.hashesFor("koroks_hidden").size(), completism.hashesFor("koroks_carry").size());
}

}  // namespace

int main() {
    std::set_terminate(logAndAbort);
    TOTK_LOG("main start build=%s", TOTK_BUILD_ID);

    if (!brls::Application::init()) {
        TOTK_LOG("Borealis init failed");
        return EXIT_FAILURE;
    }

    brls::TextureCache::instance().cache.setCapacity(kMaxCachedTextures);
    brls::Application::getPlatform()->setThemeVariant(brls::ThemeVariant::DARK);
    brls::Application::setGlobalQuit(false);

    loadGameData();

    totk::net::HttpClient::initialize();
    totk::ui::EditorTheme::instance().setWispReloadHandler(
        []() { totk::ui::ZonaiWispSession::instance().reloadFromSettings(); });
    totk::ui::EditorTheme::instance().loadStartup();
    brls::Application::createWindow("ToTK Save Editor");
    brls::Application::pushActivity(new totk::save_editor::PickerActivity(), brls::TransitionAnimation::NONE);
    if (totk::net::autoCheckEnabled()) {
        totk::ui::checkForUpdatesAsync(/*announceResult=*/false);
    }

    GLint maxTextureSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
    TOTK_LOG("gl max_texture_size=%d", maxTextureSize);

    int framesUntilConfirmed = kFramesUntilUpdateConfirmed;
    while (true) {
        if (framesUntilConfirmed > 0 && --framesUntilConfirmed == 0) totk_update_confirm();
        totk::ui::ZonaiWispSession::instance().advanceFrameClock();
        if (!brls::Application::mainLoop()) break;
    }

    totk::net::UpdateDownload::stopAndWait();
    totk::SwitchSaveMount::shutdown();
    totk::net::HttpClient::shutdown();
    return EXIT_SUCCESS;
}
