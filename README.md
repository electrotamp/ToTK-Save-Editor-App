# ToTK Save Editor

<p align="center">
  <img src="docs/images/banner.png" alt="ToTK Save Editor" width="600">
</p>

**ToTK Save Editor** is a native Nintendo Switch homebrew application for editing *The Legend of Zelda: Tears of the Kingdom* saves. It provides a controller-first interface for choosing a save, adjusting player stats, managing inventory and horses, and importing Autobuild blueprints from either the online HyruleWorks catalog or local `.cai` files.

The editor can open the save on your console directly, for any user who has one, or a backup on the SD card. **Edits to a console save are written straight into it when you press Y**, so make a backup with a save manager such as JKSV first. Edits to a backup stay in that backup until you restore it with your save manager.

> [!WARNING]
> Back up your save before editing it. This is an unofficial community project, and save editing is always performed at your own risk. Use only with your own save data and respect Nintendo's terms and applicable laws.

## Features

- Native Switch UI built with Borealis, including controller and touch support.
- Choose any console user's save, or browse the SD card for a backup folder or a single `progress.sav`.
- Save-slot picker with screenshot, in-game location name, save type/date, player stats, and completion snapshot.
- Player-stat, pouch-capacity, position, and map-pin editing.
- Inventory management for shields, weapons, bows, armor, materials, meals, Zonai devices, key items, and horses.
- Item-specific editing for durability, modifiers, fusions, food effects, armor upgrades/dyes, and horse data.
- Autobuild Favorites and History viewer, online HyruleWorks browser, and local `.cai` importer.
- Built-in save validation, game-limit clamping, icon atlas, and location-name data.

## Using ToTK Save Editor

### Controls used throughout the editor

| Control | Action |
| --- | --- |
| **D-pad / Left Stick** | Move the selection or scroll a list/grid. |
| **A** | Open, select, edit, add, or confirm the focused item. |
| **B** | Go back or cancel. |
| **L / R** | Move to the previous/next main tab; tab navigation wraps around. |
| **X** | Add an inventory item, or open the local Autobuild import browser on the Autobuild tab. |
| **Y** | Write the current save to `progress.sav`. |

Edits live in memory until you press **Y**. You can move between tabs before saving, and if you leave the editor with **B** while there are unsaved changes, it asks whether to save, discard them, or keep editing.

### 1. Save picker

The first screen lists the save slots of the user you started the app with. Select a row with **A** to load it.

To work with a different save, press **Y**, or select the row above the list that shows whose saves are open. You can then choose:

- **A user on this console.** Everyone with a *Tears of the Kingdom* save is listed.
- **A backup on the SD card.** Shortcuts appear for JKSV and Checkpoint backups if you have them, or you can browse the whole card. Open a folder that contains `slot_00`, `slot_01` and so on, then choose **Open the saves in this folder**, or pick a single `progress.sav`. Zipped backups need to be unpacked first.

Saves from the Nintendo Switch 2 Edition can hold a second save file. When there is one, the list is split into **Save file 1** and **Save file 2 (Switch 2 Edition)**.

The focused save's detail panel shows its screenshot, real in-game location name when available, date, manual/autosave state, hearts, stamina, playtime, rupees, battery cells, and the current Korok, shrine, and lightroot totals. This makes it easier to identify the correct save before making changes.

After a save loads, the editor opens on **Stats**. Returning to the picker refreshes the displayed data for the save you edited.

### 2. Stats

Use this tab to edit the player-wide values below:

- Rupees.
- Maximum hearts, stamina, and Energy Well/battery capacity.
- Pony Points.
- Weapon, bow, and shield pouch capacities.
- Player position coordinates (`X`, `Y`, and `Z`).
- Map pins: the screen shows the current count and includes **Remove All Map Pins**.

The editor shows the game version and playtime as reference information. Numeric fields and choices are constrained to supported ranges to reduce invalid values. Leaving the Stats tab applies its current controls to the loaded save; press **Y** when ready to write them to disk.

### 3. Shields, Weapons, and Bows

These three equipment tabs work the same way. The counter at the top shows used slots versus the current pouch capacity. Focus an item to see its name, details, and attached fusion; press **A** to open its editor.

In an equipment item's editor you can:

- Set durability.
- Choose a modifier and modifier value.
- Choose or replace the fused material.
- Delete the item after confirmation.

To add equipment, either select the **+** tile or press **X**. Choose an item from the icon grid; use its search control to narrow the list, then press **A** to add the chosen item. The editor will not add an item if that pouch is full.

### 4. Armors

The armor grid shows the pieces currently held. Press **A** on a piece to change its upgrade level when that armor supports upgrades, and select a dye color for dyeable armor. Non-dyeable pieces are identified in the editor. Use the **+** tile or **X** to add armor, and use **Delete Item** in a piece's editor to remove it.

### 5. Materials

Materials are stackable inventory entries. Press **A** on a material to set its quantity, or delete the stack. Add a new material with the **+** tile or **X** and select it from the searchable item grid.

### 6. Food

Food entries can be added, removed, and edited. In addition to quantity, a food editor lets you set:

- Effect type, level, and duration.
- Hearts healed.
- Sale price.

These values are clamped to the editor's supported game ranges. Add meals with the **+** tile or **X**, then select the meal in the item picker.

### 7. Zonai Devices

This tab manages your stackable Zonai-device inventory. Select an existing stack with **A** to change its quantity or delete it. Use **+** or **X** to choose and add another device.

### 8. Key Items

Use this tab for stackable key-item entries. Select an entry to change its quantity or remove it; use **+** or **X** to add an available key item.

### 9. Horses

The Horses tab lists the horses stored in the save. Select a horse with **A** to open a detailed editor, where you can change:

- Name and bond.
- Strength, speed, stamina, and pull.
- Horse type, coat/color type, and foot type.
- Mane, saddle, reins, stable-portrait pattern, eye color, and portrait color channels.

Use **+** or **X** to add a horse and **Delete Item** to remove one. As with other categories, the displayed capacity controls how many entries can be held.

In a new game with horses waiting to transfer from *Breath of the Wild*, this tab stays locked until they have arrived. Visit a stable and register a horse in the game first.

### 10. Autobuild

The Autobuild tab shows the save's builds: up to 8 **Favorites**, as in the game, and the rest of its 30 builds as **History**. Each card can use the game cache's thumbnail or a locally stored preview image when available.

#### Browse HyruleWorks online

1. Select **Browse HyruleWorks Catalog** and press **A**.
2. The newest builds on the site are listed. Press **A** to open one, **L/R** to see newer or older builds, or **Y** to refresh the list. To find something specific, search hyruleworks.com on a phone or PC, then press **X** and enter the number at the end of the build's web address.
3. The build detail screen shows the build name, creator, description, and every available preview image. Use **L/R** there to cycle images.
4. Press **A** to download and validate the blueprint.
5. Select one of the 8 Favorites slots, or choose **New History Entry** to add it to History. An occupied Favorite is explicitly marked before you choose it.
6. The import is added to the save you have open. Press **Y** on the main editor to write it to the save.

An internet connection is required only for catalog browsing, images, and downloading online blueprints. Builds without an importable blueprint are excluded from the catalog list.

#### Import a local `.cai` blueprint

1. Copy one or more `.cai` files anywhere on the Switch SD card.
2. From the Autobuild tab, press **X** for **Import from SD**.
3. Browse folders, select a `.cai` file, and let the editor validate it.
4. Choose a Favorite slot or **New History Entry**, as with an online import.

Local imports require no internet connection. The editor writes the blueprint payload and related camera data needed by the save; it does not promise to refresh Nintendo's in-game render cache, so a reused in-game tile can temporarily show an older thumbnail even though the imported build data is present.

> [!CAUTION]
> **Notes regarding Autobuild**

If you care about the icon being updated, then after import, go into the game, and if there isn't already the max amount of items on the build, then add something like a flower, and it will register as a new build that you can save or use from history.

Prior to importing any autobuilds, you should make a backup of both the savegame and cache files using JKSV. The way they get imported into the game isn't 100% stable when it comes to the icons and `.cai` files. Unfortunately the way it's designed, it isn't just a simple replace one build with another. One thing believed to have completely broken the autobuilds and icon updates was adding an object that wasn't normally obtainable (Zelda's cutscene torch), so avoiding those types of items is advised. Again, back up both cache and save with JKSV prior to any imports to be safe.


### 11. About

The About tab shows the version of the app and recognizes the save-format researchers, data sources, community resources, libraries, and port author that make the project possible. Full linked credits are below.

## Building

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the packages `switch-dev`, `switch-glfw`, `switch-curl`, `switch-mbedtls` and `switch-cmake`, and a folder without spaces in its path.

```bash
git clone --recurse-submodules=lib/borealis https://github.com/electrotamp/ToTK-Save-Editor-App.git
cd ToTK-Save-Editor-App
git -C lib/borealis apply ../../scripts/borealis.patch
bash scripts/build_save_editor.sh
```

The result is `build-switch/totk_save_editor.nro`. Set `DEVKITPRO` first if devkitPro is not in `/opt/devkitpro`. Pass `-DTOTK_NXLINK_DEBUG=ON` to see the log on a PC when starting the app with `nxlink -s`.

## Credits

| Credit | Contribution |
| --- | --- |
| [Marc Robledo](https://github.com/marcrobledo/savegame-editors/tree/master/zelda-totk) | Original web editor, save parsing/writing reference, hash database, item icons, and UI assets. |
| [MacSpazzy](https://github.com/MacSpazzy) | Hash-cracking and save research; original Autobuilder blueprint viewer/editor work. |
| [MrCheeze](https://github.com/MrCheeze) | Hash-cracking and save research. |
| [Karlos007](https://github.com/Karlos007) | Hash-cracking/save research and horse data. |
| [JonJaded](https://github.com/JonJaded) and [Ozymandias07](https://github.com/Ozymandias07) | Horse data research. |
| Echocolat, Exincracci, HylianLZ, ApacheThunder, Phil, and savage13 | Additional item/hash research reflected in the original editor's acknowledgements. |
| [xiyuesaves](https://github.com/xiyuesaves) | Filterable item-dropdown contribution to the reference editor. |
| [zeldamods / objmap-totk](https://github.com/zeldamods/objmap-totk) | Extracted game message data used to map internal location identifiers to real in-game names. |
| [HyruleWorks](https://www.hyruleworks.com/) | Community catalog of Autobuild blueprints used by the in-app online browser. |
| [Borealis](https://github.com/xfangfang/borealis) | Nintendo Switch-native UI framework, maintained by xfangfang, natinusala, and contributors. |
| [devkitPro](https://devkitpro.org/) and [libnx](https://github.com/switchbrew/libnx) | Nintendo Switch homebrew toolchain and system library. |
| [JKSV](https://github.com/J-D-K/JKSV) | Recommended save-manager workflow for exporting and restoring saves. |
| [electrotamp](https://github.com/electrotamp) | ToTK Save Editor Switch homebrew port. |

See [ATTRIBUTION.md](ATTRIBUTION.md) for the source attribution notes. Item icons and related reference assets remain subject to the original project's licensing and should not be redistributed separately without respecting those terms.
