#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "save/variable_store.hpp"

namespace totk {

// The ".cai" blueprint format, as documented by Marc Robledo's save editor.
struct AutobuilderCai {
    static constexpr const char* kHeader = "CmbAct";
    static constexpr size_t kHeaderSize = 6;

    // Size of a blueprint in the save, starting with "CmbAct". Every element has this exact size.
    static constexpr size_t kCaiSize = 6688;
    // A draft saved by the game has an extra block, which isn't used here.
    static constexpr size_t kDraftSize = kCaiSize + 1152;
    // Files made by save editors add the camera position and target, 12 bytes each.
    static constexpr size_t kEditorSize = kCaiSize + 12 + 12;

    std::vector<uint8_t> combinedActorInfo;  // kCaiSize bytes when valid
    Vec3 cameraPos{};
    Vec3 cameraAt{};
    bool hasCamera = false;

    bool valid() const { return combinedActorInfo.size() == kCaiSize; }
};

// Accepts any of the three sizes above. Returns false and sets `error` otherwise.
bool parseAutobuilderCai(const std::vector<uint8_t>& bytes, AutobuilderCai& out, std::string& error);

}  // namespace totk
