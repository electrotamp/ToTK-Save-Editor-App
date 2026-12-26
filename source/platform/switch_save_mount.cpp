#include "platform/switch_save_mount.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <switch.h>
#include <unistd.h>

#include <dirent.h>
#include <sys/stat.h>

#include "util/totk_log.hpp"

namespace totk {

namespace {

constexpr const char* kMountName = "totk";
constexpr const char* kSaveRoot = "totk:/";

std::string gLastError;
bool gMounted = false;
u64 gTitleId = 0;
AccountUid gUser{};

bool isTotkTitleId(u64 applicationId) {
    return applicationId >= 0x0100F2C0115B6000ULL && applicationId <= 0x0100F2C0115B7FFFULL;
}

bool uidEquals(const AccountUid& a, const AccountUid& b) {
    return a.uid[0] == b.uid[0] && a.uid[1] == b.uid[1];
}

bool saveHasSlotFolders() {
    for (int i = 0; i < 6; ++i) {
        char path[48];
        std::snprintf(path, sizeof(path), "%sslot_0%d/progress.sav", kSaveRoot, i);
        if (access(path, F_OK) == 0) return true;
        // The Switch 2 Edition's second save file.
        std::snprintf(path, sizeof(path), "%s01/slot_0%d/progress.sav", kSaveRoot, i);
        if (access(path, F_OK) == 0) return true;
    }
    return false;
}

Result initializeAccounts() {
    const Result rc = accountInitialize(AccountServiceType_System);
    return R_SUCCEEDED(rc) ? rc : accountInitialize(AccountServiceType_Application);
}

// Requires initializeAccounts(). Empty if the profile can't be read, e.g. save
// data left behind by a user who has since been deleted.
std::string readNickname(const AccountUid& user) {
    AccountProfile profile{};
    if (R_FAILED(accountGetProfile(&profile, user))) return {};
    AccountProfileBase base{};
    std::string name;
    if (R_SUCCEEDED(accountProfileGet(&profile, nullptr, &base))) {
        name.assign(base.nickname, strnlen(base.nickname, sizeof(base.nickname)));
    }
    accountProfileClose(&profile);
    return name;
}

Result getPreselectedUser(AccountUid* user) {
    Result rc = initializeAccounts();
    if (R_FAILED(rc)) return rc;

    rc = accountGetPreselectedUser(user);
    accountExit();
    return rc;
}

Result findTotkSaveForUser(const AccountUid& user, u64* outApplicationId) {
    FsSaveDataInfoReader reader{};
    Result rc = fsOpenSaveDataInfoReader(&reader, FsSaveDataSpaceId_User);
    if (R_FAILED(rc)) return rc;

    FsSaveDataInfo info{};
    s64 totalEntries = 0;
    bool found = false;

    while (true) {
        rc = fsSaveDataInfoReaderRead(&reader, &info, 1, &totalEntries);
        if (R_FAILED(rc) || totalEntries == 0) break;
        if (info.save_data_type != FsSaveDataType_Account) continue;
        if (!isTotkTitleId(info.application_id)) continue;
        if (!uidEquals(info.uid, user)) continue;

        *outApplicationId = info.application_id;
        found = true;
        break;
    }

    fsSaveDataInfoReaderClose(&reader);
    return found ? 0 : MAKERESULT(Module_Libnx, LibnxError_NotFound);
}

Result findAnyTotkSave(u64* outApplicationId, AccountUid* outUser) {
    FsSaveDataInfoReader reader{};
    Result rc = fsOpenSaveDataInfoReader(&reader, FsSaveDataSpaceId_User);
    if (R_FAILED(rc)) return rc;

    FsSaveDataInfo info{};
    s64 totalEntries = 0;
    bool found = false;

    while (true) {
        rc = fsSaveDataInfoReaderRead(&reader, &info, 1, &totalEntries);
        if (R_FAILED(rc) || totalEntries == 0) break;
        if (info.save_data_type != FsSaveDataType_Account) continue;
        if (!isTotkTitleId(info.application_id)) continue;

        *outApplicationId = info.application_id;
        *outUser = info.uid;
        found = true;
        break;
    }

    fsSaveDataInfoReaderClose(&reader);
    return found ? 0 : MAKERESULT(Module_Libnx, LibnxError_NotFound);
}

bool tryMount(u64 applicationId, const AccountUid& user) {
    if (gMounted) {
        fsdevUnmountDevice(kMountName);
        // Cleared now, so a failure below doesn't leave it looking mounted.
        gMounted = false;
        gTitleId = 0;
        gUser = AccountUid{};
    }

    const Result rc = fsdevMountSaveData(kMountName, applicationId, user);
    if (R_FAILED(rc)) {
        gLastError = "fsdevMountSaveData failed: 0x" + std::to_string(static_cast<unsigned>(rc));
        return false;
    }

    if (!saveHasSlotFolders()) {
        fsdevUnmountDevice(kMountName);
        gLastError = "Mounted Tears of the Kingdom save data but no slot_00..slot_05 folders were found.";
        return false;
    }

    gMounted = true;
    gTitleId = applicationId;
    gUser = user;
    gLastError.clear();

    return true;
}

}  // namespace

bool SwitchSaveMount::initialize() {
    if (gMounted) return true;

    AccountUid user{};
    const bool havePreselectedUser = R_SUCCEEDED(getPreselectedUser(&user));

    u64 applicationId = 0;
    if (havePreselectedUser && R_SUCCEEDED(findTotkSaveForUser(user, &applicationId))) {
        return tryMount(applicationId, user);
    }

    // Started without choosing a user, so look for whoever has a save.
    AccountUid discoveredUser{};
    if (R_SUCCEEDED(findAnyTotkSave(&applicationId, &discoveredUser))) {
        return tryMount(applicationId, discoveredUser);
    }

    if (havePreselectedUser) {
        static const u64 kKnownTitleIds[] = {
            0x0100F2C0115B6000ULL,  // US
            0x0100F2C0115B6800ULL,  // EU
            0x0100F2C0115B7000ULL,  // JP
            0x0100F2C0115B7800ULL,  // CN/HK/TW/KR
        };

        for (u64 titleId : kKnownTitleIds) {
            if (tryMount(titleId, user)) return true;
        }
    }

    gLastError = havePreselectedUser ? "No Tears of the Kingdom save data found for the active user."
                                     : "No Tears of the Kingdom save data found on this console.";
    return false;
}

void SwitchSaveMount::shutdown() {
    if (gMounted) {
        fsdevUnmountDevice(kMountName);
        gMounted = false;
        gTitleId = 0;
        gUser = AccountUid{};
    }
}

std::vector<SaveUser> SwitchSaveMount::listUsers() {
    std::vector<SaveUser> users;

    FsSaveDataInfoReader reader{};
    const Result openRc = fsOpenSaveDataInfoReader(&reader, FsSaveDataSpaceId_User);
    if (R_FAILED(openRc)) {
        TOTK_LOG("save users: enumeration failed rc=0x%x", static_cast<unsigned>(openRc));
        return users;
    }
    while (true) {
        FsSaveDataInfo info{};
        s64 totalEntries = 0;
        if (R_FAILED(fsSaveDataInfoReaderRead(&reader, &info, 1, &totalEntries)) || totalEntries == 0) break;
        if (info.save_data_type != FsSaveDataType_Account || !isTotkTitleId(info.application_id)) continue;

        SaveUser user;
        user.applicationId = info.application_id;
        user.uid[0] = info.uid.uid[0];
        user.uid[1] = info.uid.uid[1];
        user.mounted = gMounted && gTitleId == info.application_id && uidEquals(gUser, info.uid);
        users.push_back(std::move(user));
    }
    fsSaveDataInfoReaderClose(&reader);

    const bool haveAccounts = R_SUCCEEDED(initializeAccounts());
    for (size_t i = 0; i < users.size(); ++i) {
        if (haveAccounts) users[i].name = readNickname(AccountUid{{users[i].uid[0], users[i].uid[1]}});
        if (users[i].name.empty()) users[i].name = "User " + std::to_string(i + 1);
    }
    if (haveAccounts) accountExit();

    TOTK_LOG("save users: found=%zu", users.size());
    return users;
}

bool SwitchSaveMount::mountUser(const SaveUser& user) {
    const AccountUid uid{{user.uid[0], user.uid[1]}};
    if (gMounted && gTitleId == user.applicationId && uidEquals(gUser, uid)) return true;

    const bool hadPrevious = gMounted;
    const u64 previousTitle = gTitleId;
    const AccountUid previousUser = gUser;

    if (tryMount(user.applicationId, uid)) return true;

    const std::string error = gLastError;
    TOTK_LOG("save users: mount failed: %s", error.c_str());
    if (hadPrevious) tryMount(previousTitle, previousUser);
    gLastError = error;
    return false;
}

std::string SwitchSaveMount::mountedUserName() {
    if (!gMounted) return {};
    if (R_FAILED(initializeAccounts())) return {};
    const std::string name = readNickname(gUser);
    accountExit();
    return name;
}

bool SwitchSaveMount::isMounted() {
    return gMounted;
}

std::string SwitchSaveMount::saveRoot() {
    return gMounted ? kSaveRoot : std::string{};
}

bool SwitchSaveMount::commit() {
    if (!gMounted) return false;
    const Result rc = fsdevCommitDevice(kMountName);
    if (R_FAILED(rc)) {
        gLastError = "Failed to commit save changes: 0x" + std::to_string(static_cast<unsigned>(rc));
        return false;
    }
    return true;
}

const std::string& SwitchSaveMount::lastError() {
    return gLastError;
}

// The game's own cache storage, which holds the thumbnails.
constexpr const char* kCacheMountName = "totkcache";
constexpr const char* kCacheRoot = "totkcache:/";

// Calls `fn` while the cache is mounted. Returns false if it can't be mounted.
template <typename Fn>
bool withCacheStorageMounted(u64 titleId, Fn&& fn) {
    for (u16 index = 0; index < 4; ++index) {
        const Result rc = fsdevMountCacheStorage(kCacheMountName, titleId, index);
        if (R_SUCCEEDED(rc)) {
            fn();
            fsdevUnmountDevice(kCacheMountName);
            return true;
        }
    }
    return false;
}

bool SwitchSaveMount::readAutobuildDraftIcons(const std::vector<size_t>& slotIndexes,
                                              std::vector<std::vector<uint8_t>>& outBytesPerIndex) {
    outBytesPerIndex.assign(slotIndexes.size(), {});
    if (!gMounted) return false;

    const bool mounted = withCacheStorageMounted(gTitleId, [&] {
        size_t newestDraftId = 0;
        bool foundAnyDraft = false;
        if (DIR* dir = opendir((std::string(kCacheRoot) + "icon").c_str())) {
            while (dirent* entry = readdir(dir)) {
                size_t id = 0;
                char trailing = '\0';
                if (std::sscanf(entry->d_name, "Draft_%zu.png%c", &id, &trailing) == 1) {
                    newestDraftId = foundAnyDraft ? std::max(newestDraftId, id) : id;
                    foundAnyDraft = true;
                }
            }
            closedir(dir);
        }
        if (!foundAnyDraft) {
            TOTK_LOG("icon cache: no Draft_NNN.png files found; no Autobuild thumbnails can be resolved");
            return;
        }

        // If two builds share an Index, there is no telling whose picture it is, so show neither.
        std::unordered_map<size_t, size_t> indexCounts;
        for (const size_t index : slotIndexes) ++indexCounts[index];

        TOTK_LOG("icon cache: resolver newest=%zu current_window=%zu..%zu requests=%zu", newestDraftId,
                 newestDraftId >= 29 ? newestDraftId - 29 : 0, newestDraftId, slotIndexes.size());
        size_t found = 0;
        for (size_t i = 0; i < slotIndexes.size(); ++i) {
            const size_t slotIndex = slotIndexes[i];
            if (slotIndex >= 30 || slotIndex > newestDraftId) {
                TOTK_LOG("icon cache: invalid Index=%zu (newest=%zu), skipping", slotIndex, newestDraftId);
                continue;
            }
            if (indexCounts[slotIndex] > 1) {
                TOTK_LOG("icon cache: duplicate Index=%zu appears %zu times, refusing ambiguous cache fallback",
                         slotIndex, indexCounts[slotIndex]);
                continue;
            }

            const size_t draftId = newestDraftId - slotIndex;
            char path[64];
            std::snprintf(path, sizeof(path), "%sicon/Draft_%03zu.png", kCacheRoot, draftId);

            FILE* file = std::fopen(path, "rb");
            if (!file) {
                continue;
            }
            std::fseek(file, 0, SEEK_END);
            const long size = std::ftell(file);
            // Real thumbnails are at least 7 KB; anything much smaller is broken.
            constexpr long kMinPlausibleIconBytes = 2048;
            if (size < kMinPlausibleIconBytes) {
                TOTK_LOG("icon cache: skipping implausibly small %s (%ld bytes) - treating as corrupt/placeholder",
                         path, size);
                std::fclose(file);
                continue;
            }
            std::fseek(file, 0, SEEK_SET);

            std::vector<uint8_t> bytes(static_cast<size_t>(size));
            const size_t readCount = std::fread(bytes.data(), 1, bytes.size(), file);
            std::fclose(file);
            if (readCount == bytes.size()) {
                ++found;
                outBytesPerIndex[i] = std::move(bytes);
            }
        }
        TOTK_LOG("icon cache: found %zu of %zu", found, slotIndexes.size());
    });
    if (!mounted) {
        TOTK_LOG("icon cache: could not mount CacheStorage to read %zu draft icon(s)", slotIndexes.size());
    }
    return mounted;
}

}  // namespace totk
