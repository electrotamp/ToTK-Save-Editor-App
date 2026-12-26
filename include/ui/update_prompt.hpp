#pragma once

namespace totk::ui {

// Looks for a newer release in the background and offers it. `announceResult` also shows a message
// when there is nothing new or the check failed.
void checkForUpdatesAsync(bool announceResult);

}  // namespace totk::ui
