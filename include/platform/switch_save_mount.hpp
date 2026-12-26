#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace totk {

// One console user who has Tears of the Kingdom save data.
struct SaveUser {
    uint64_t applicationId = 0;
    uint64_t uid[2] = {0, 0};
    std::string name;
    bool mounted = false;  // the user whose save is currently open at totk:/
};

// Mounts a user's Tears of the Kingdom save at totk:/.
class SwitchSaveMount {
public:
    // Mounts the active user's save. Safe to call again.
    static bool initialize();
    static void shutdown();

    // Every console user with Tears of the Kingdom save data, in the order the console lists
    // them. Empty if save data can't be enumerated.
    static std::vector<SaveUser> listUsers();

    // Switches totk:/ to another user's save. If it can't be opened, the
    // previously mounted save (if any) is remounted and false is returned,
    // with the reason in lastError(). On success the caller must drop any save
    // it has open: every user's save mounts at the same path.
    static bool mountUser(const SaveUser& user);

    // Display name of the user whose save is mounted; empty if none.
    static std::string mountedUserName();

    static bool isMounted();
    static std::string saveRoot();
    static bool commit();

    static const std::string& lastError();

    // Reads the game's cached thumbnail for each AutoBuilder.Draft.Content.Index value. Files are
    // named Draft_NNN by a counter that never resets, so Index 0 is the highest NNN and NNN =
    // highest - Index. The result has one entry per requested value, empty when there is no usable
    // picture. Returns false only if the cache can't be mounted.
    static bool readAutobuildDraftIcons(const std::vector<size_t>& slotIndexes,
                                        std::vector<std::vector<uint8_t>>& outBytesPerIndex);
};

}  // namespace totk
