cmake_minimum_required(VERSION 3.13)

set(BOREALIS_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/lib/borealis/library)
include(${BOREALIS_LIBRARY}/cmake/commonOption.cmake)
include(${BOREALIS_LIBRARY}/cmake/toolchain.cmake)

# Windows: devkitPro's make can't read the dependency files the compiler writes.
set(CMAKE_DEPENDS_USE_COMPILER OFF)

project(totk_save_editor VERSION 1.1.0)

option(TOTK_NXLINK_DEBUG "Send the log to nxlink on a PC, and build without optimization" OFF)

add_subdirectory(${BOREALIS_LIBRARY} lib/borealis/library)

add_executable(${PROJECT_NAME}
    source/main.cpp
    source/save_editor/save_editor_app.cpp
    source/save_editor/save_source_activity.cpp
    source/save_editor/tab_host_activity.cpp
    source/save_editor/glow_panel.cpp
    source/save_editor/heart_icon.cpp
    source/save_editor/save_editor_item_picker.cpp
    source/save_editor/save_editor_weapon_edit.cpp
    source/save_editor/save_editor_stats.cpp
    source/save_editor/save_editor_pouch.cpp
    source/save_editor/tab_order.cpp
    source/app/app_state.cpp
    source/ui/item_database.cpp
    source/ui/item_editor_ui.cpp
    source/ui/bounded_numeric_cell.cpp
    source/ui/pouch_item_display.cpp
    source/save/save_editor.cpp
    source/save/marc_file.cpp
    source/save/variable_store.cpp
    source/save/murmur_hash.cpp
    source/save/caption_parser.cpp
    source/save/location_names.cpp
    source/save/game_limits.cpp
    source/ui/zonai_wisp_overlay.cpp
    source/ui/zonai_wisp_session.cpp
    source/ui/zonai_wisp_settings.cpp
    source/ui/zonai_wisp_simulator.cpp
    source/ui/editor_theme.cpp
    source/ui/theme_import_activity.cpp
    source/save/armor_upgrades.cpp
    source/save/horse_defaults.cpp
    source/save/horse_enums.cpp
    source/save/item_enums.cpp
    source/save/completism_data.cpp
    source/save/autobuilder_cai.cpp
    source/net/http_client.cpp
    source/net/hyruleworks_client.cpp
    source/platform/update_install.cpp
    source/net/update_client.cpp
    source/ui/update_prompt.cpp
    source/ui/autobuild_slot_picker.cpp
    source/ui/autobuild_import_activity.cpp
    source/ui/autobuild_catalog_activity.cpp
    source/ui/autobuild_detail_activity.cpp
    source/ui/autobuild_icon_store.cpp
    source/ui/autobuild_card.cpp
    source/util/icon_atlas.cpp
    source/util/image_loader.cpp
    source/util/resource_loader.cpp
    source/util/file_text.cpp
    source/util/totk_log.cpp
    source/platform/switch_save_mount.cpp
    source/platform/switch_wrapper.c
)

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_include_directories(${PROJECT_NAME} PRIVATE include source)
target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections)
target_compile_definitions(${PROJECT_NAME} PRIVATE APP_VERSION_STRING="${PROJECT_VERSION}")
if (TOTK_NXLINK_DEBUG)
    target_compile_definitions(${PROJECT_NAME} PRIVATE TOTK_NXLINK_DEBUG=1)
    target_compile_options(${PROJECT_NAME} PRIVATE -O0)
endif()
target_link_libraries(${PROJECT_NAME} PRIVATE borealis glfw3 EGL glapi drm_nouveau curl z mbedcrypto nx m)

set(ROMFS ${CMAKE_BINARY_DIR}/resources)
set(RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/resources)
set(BOREALIS_RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/lib/borealis/resources)
add_custom_target(${PROJECT_NAME}.nro ALL DEPENDS ${PROJECT_NAME}
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${ROMFS}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALIS_RESOURCES}/material ${ROMFS}/material
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALIS_RESOURCES}/img/sys ${ROMFS}/img/sys
    COMMAND ${CMAKE_COMMAND} -E make_directory ${ROMFS}/i18n/en-US ${ROMFS}/i18n/zh-Hans
    COMMAND ${CMAKE_COMMAND} -E copy ${BOREALIS_RESOURCES}/i18n/en-US/hints.json ${ROMFS}/i18n/en-US/
    COMMAND ${CMAKE_COMMAND} -E copy ${BOREALIS_RESOURCES}/i18n/zh-Hans/hints.json ${ROMFS}/i18n/zh-Hans/
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${RESOURCES}/data ${ROMFS}/data
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${RESOURCES}/assets/icon_atlas ${ROMFS}/assets/icon_atlas
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${RESOURCES}/assets/wallpaper ${ROMFS}/assets/wallpaper
    COMMAND ${NX_NACPTOOL_EXE} --create "ToTK Save Editor" "ToTK Save Editor" "${PROJECT_VERSION}"
            ${PROJECT_NAME}.nacp --titleid=0x0100000005134C00
    COMMAND ${NX_ELF2NRO_EXE} ${PROJECT_NAME}.elf ${PROJECT_NAME}.nro
            --icon=${RESOURCES}/img/icon.jpg --nacp=${PROJECT_NAME}.nacp --romfsdir=${ROMFS}
)
