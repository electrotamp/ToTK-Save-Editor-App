#pragma once

#include <functional>

namespace totk::ui {

// Where an import should go: one of the Favorites, or a new history entry.
struct AutobuildImportTarget {
    bool isFavorite = false;
    int favoriteIndex = -1;  // 0 to SaveEditor::kMaxAutobuildFavorites - 1
};

// Lets the user pick a Favorite or a history entry. The picker has closed by the time onPicked runs,
// so it may close the caller's screen too.
void pushAutobuildSlotPicker(std::function<void(AutobuildImportTarget)> onPicked);

}  // namespace totk::ui
