#pragma once

// Puts a downloaded update in place, and repairs one that was cut off. The new app is only swapped
// in after romfs is closed, since an open file can't be moved on the SD card. It is swapped by
// renaming, and the old app stays beside it as "<name>-previous.nro" until the new one has started
// properly, so a working app is on the card at every step. This is plain C because userAppInit() and
// userAppExit() in switch_wrapper.c call it.

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Before romfsInit(). argv0 may be NULL. Finishes or undoes an update that was
// cut off, and returns the file this app's own data should be read from.
const char* totk_update_startup(const char* argv0);

// After romfsExit(). Swaps in the update handed to totk_update_schedule(), if
// any. Returns the file to start next, or NULL to go back to the Homebrew Menu.
const char* totk_update_finish(void);

// Once the app has clearly started: the previous version isn't needed any more.
void totk_update_confirm(void);

// Where an update is downloaded to.
const char* totk_update_download_path(void);

// Swap the downloaded file in when the app exits.
void totk_update_schedule(bool restart);
bool totk_update_scheduled(void);

// True if the file is a whole Switch app: a cut-off download is not.
// expectedSize 0 means unknown.
bool totk_update_valid_app(const char* path, uint64_t expectedSize);

#ifdef __cplusplus
}
#endif
