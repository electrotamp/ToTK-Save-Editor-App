# Changelog

## v1.1.0

- Choose whose save to edit: press Y on the save picker to switch between the console users who have a Tears of the Kingdom save.
- Open saves from the SD card: browse to a folder of save slots, such as an unpacked JKSV or Checkpoint backup, or to a single `progress.sav`.
- Backing out of a save with unsaved changes now asks whether to save, discard them, or keep editing.
- Fixed equipment above 70 durability being worn down whenever a save was written. Hylian Shields were hit hardest, dropping from 800 to 70. Hylian Shields already lowered by an earlier version can be set back to 800 on the Shields tab.
- Fixed browsing HyruleWorks after the site changed. The newest builds are listed, L and R page through older ones, and any build can be opened by its number.
- Safer app updates: downloads continue after a dropped connection, show their progress and can be cancelled, and are checked against GitHub before anything is replaced. The previous version is kept until the new one has started, and an update never restarts the app over unsaved changes.
- Faster start and save loading, and a fix for memory that was lost each time a screen was opened.
- Fixed a failed write, such as on a full SD card, sometimes being reported as a successful save.

## v1.0.1

- Fixed a crash when opening the Bows tab on a save with no bows in the inventory.
- Restored arrow editing on the Bows tab (an Arrows tile for viewing and editing your arrow count).
- Added an in-app updater: ToTK Save Editor checks for new releases on launch and can download and install them from the About tab.

## v1.0.0

Initial release of ToTK Save Editor for Nintendo Switch homebrew.
