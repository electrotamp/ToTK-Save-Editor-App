#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "save/autobuilder_cai.hpp"
#include "save/item_types.hpp"
#include "save/marc_file.hpp"
#include "save/variable_store.hpp"

namespace totk {

// One of the game's Favorites buttons, newest first. `favoriteIndex` is only this app's position;
// `draftPosition` is the record's place in autobuilderSlots() and is valid only when `occupied`.
struct AutobuilderFavoriteSlot {
    int favoriteIndex = -1;
    bool occupied = false;
    size_t draftPosition = 0;
};

struct GameVersion {
    std::string label;
    size_t fileSize;
    uint32_t header;
    uint32_t metaDataStart;
};

struct SaveSlotInfo {
    int slotIndex = -1;
    // The Switch 2 Edition keeps a second save file in a "01/" subfolder with its own slot_00 to
    // slot_05. 1 is the ordinary one, 2 the one under "01/".
    int saveFile = 1;
    std::string captionPath;
    std::string progressPath;
    std::string dateLabel;
    std::string formattedDate;
    int64_t sortKey = 0;
    bool autosave = false;
    bool hasCaption = false;
    std::vector<uint8_t> thumbnailJpeg;
    std::string locationName;  // empty if unknown
};

struct PlayerStats {
    std::string playtime;
    uint32_t rupees = 0;
    uint32_t maxHearts = 0;
    uint32_t maxStamina = 0;
    float maxBattery = 0;
    uint32_t ponyPoints = 0;
    uint32_t pouchWeapons = 0;
    uint32_t pouchBows = 0;
    uint32_t pouchShields = 0;
    Vec3 savePos{};
    uint32_t parasailPattern = 0;
    bool ultraHand = false;
    bool fusion = false;
    bool ascend = false;
    bool recall = false;
    bool autobuilder = false;
    bool amiibo = false;
    int mapPinCount = 0;
};

class SaveEditor {
public:
    SaveEditor();

    bool loadProgress(const std::string& path);
    bool saveProgress(const std::string& path);
    bool isLoaded() const { return loaded_; }

    // Forgets the open save. Every user's save mounts at the same totk:/ path, so call this whenever
    // the source changes, or one user's data could overwrite another's.
    void unload();

    // Change tracking for "save or discard?". markUnchanged() sets the baseline after loading, and
    // saveProgress() moves it. It compares what would be written, so undoing an edit by hand counts
    // as no change.
    void markUnchanged();
    bool hasUnsavedChanges();

    const PlayerStats& stats() const { return stats_; }
    PlayerStats& stats() { return stats_; }

    std::string gameVersion() const { return gameVersion_; }

    std::map<std::string, std::vector<EquipmentItem>>& equipment() { return equipment_; }
    std::map<std::string, std::vector<StackItem>>& stackItems() { return stackItems_; }
    std::vector<ArmorItem>& armors() { return armors_; }
    std::vector<HorseItem>& horses() { return horses_; }
    std::vector<AutoBuilderSlot>& autobuilderSlots() { return autobuilderSlots_; }

    void reloadFromFile();
    void applyStatsToFile();
    void saveAllPouches();
    void saveAutobuilder();

    // The game shows at most 8 Favorites.
    static constexpr int kMaxAutobuildFavorites = 8;

    // The Favorites buttons as the game orders them, always kMaxAutobuildFavorites entries.
    std::vector<AutobuilderFavoriteSlot> autobuilderFavoriteSlots() const;

    // Adds `blueprint` the way the game adds a new build: it replaces the oldest record that isn't a
    // favorite, becomes Index 0, and moves the newer ones up by one. A favorite already in the
    // chosen slot becomes an ordinary history entry.
    bool importAutobuilderFavorite(int favoriteIndex, const AutobuilderCai& blueprint, std::string& error,
                                   size_t* outDraftPosition = nullptr);

    // Adds `blueprint` as the newest history entry, in place of the oldest that isn't a favorite.
    bool importAutobuilderHistory(const AutobuilderCai& blueprint, std::string& error,
                                  size_t* outDraftPosition = nullptr);

    bool removeAllMapPins();
    // How many of CompletismData::hashesFor(category) are set in this save.
    int countCompletedHashes(const std::string& category) const;

    bool addEquipmentItem(const std::string& category, const std::string& id);
    bool addStackItem(const std::string& category, const std::string& id);
    bool addArrows();
    bool hasArrows() const;
    bool addArmorItem(const std::string& id);
    bool addHorseItem(const std::string& id);
    bool removeEquipmentItem(const std::string& category, size_t index);
    bool removeStackItem(const std::string& category, size_t index);
    bool removeArmorItem(size_t index);
    bool removeHorseItem(size_t index);
    size_t equipmentCapacity(const std::string& category) const;
    size_t stackSlotCapacity(const std::string& category) const;
    size_t armorCapacity() const;
    size_t horseCapacity() const;
    bool horseImportPending() const noexcept;

    VariableStore& vars() { return *vars_; }
    MarcFile& file() { return file_; }

    // Lists save file 1 and, when present, save file 2.
    static std::vector<SaveSlotInfo> scanSaveDirectory(const std::string& basePath);

    // True if basePath directly holds at least one slot of either save file.
    static bool hasSaveSlots(const std::string& basePath);

    // Describes one standalone progress.sav, using a caption.sav beside it if
    // there is one.
    static SaveSlotInfo describeSaveFile(const std::string& progressPath);

    // Cheap header/size check for file browsing; loadProgress() still does
    // the full validation.
    static bool looksLikeProgressSave(const std::string& path);

private:
    bool insertAutobuilderNewest(const AutobuilderCai& blueprint, bool favorite, std::string& error,
                                 size_t* outDraftPosition);
    struct HashEntry {
        uint32_t hash;
        std::string name;
        bool isPointer;
        // Lets a save load without this hash, for fields that not every game version has.
        bool optional = false;
    };

    bool hasHash(const std::string& key) const { return offsets_.count(key) > 0; }

    MarcFile file_;
    std::unique_ptr<VariableStore> vars_;
    bool loaded_ = false;

    void applyEditsToFile();
    uint64_t fileFingerprint() const;
    bool trackingChanges_ = false;
    uint64_t unchangedFingerprint_ = 0;
    bool gameMod_ = false;
    std::string gameVersion_;
    std::string loadedPath_;
    PlayerStats stats_;
    size_t guidsArrayOffset_ = 0;
    std::vector<uint64_t> guids_;
    std::unordered_map<std::string, size_t> offsets_;

    std::map<std::string, std::vector<EquipmentItem>> equipment_;
    std::map<std::string, std::vector<StackItem>> stackItems_;
    std::vector<ArmorItem> armors_;
    std::vector<HorseItem> horses_;
    std::vector<AutoBuilderSlot> autobuilderSlots_;

    static const std::vector<GameVersion> kGameVersions;
    static const std::vector<HashEntry> kCoreHashes;

    bool validateAndIndex();
    bool resolveOffsets();
    void loadGuids();
    void loadStats();
    void loadPouches();
    void loadHorses();
    void loadAutobuilder();
    void saveHorses();
    size_t offsetFor(const std::string& key) const;
    size_t pointerFor(const std::string& key) const;
};

}  // namespace totk
