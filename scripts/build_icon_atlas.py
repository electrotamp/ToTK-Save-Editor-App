#!/usr/bin/env python3
"""Packs resources/assets/item_icons into the one picture the app loads.

Run it after adding or changing an icon, and commit the result. Needs Pillow.
"""
import json
from pathlib import Path

from PIL import Image

RESOURCES = Path(__file__).resolve().parent.parent / "resources"
ICONS = RESOURCES / "assets" / "item_icons"
OUTPUT = RESOURCES / "assets" / "icon_atlas"
CELL = 128
COLUMNS = 47


def main():
    icons = sorted(ICONS.rglob("*.png"), key=lambda icon: icon.relative_to(ICONS).as_posix().lower().split("/"))
    rows = -(-len(icons) // COLUMNS)
    sheet = Image.new("RGBA", (COLUMNS * CELL, rows * CELL), (0, 0, 0, 0))
    entries = {}
    for index, path in enumerate(icons):
        x, y = index % COLUMNS * CELL, index // COLUMNS * CELL
        icon = Image.open(path).convert("RGBA")
        sheet.paste(icon, (x + max(0, (CELL - icon.width) // 2), y + max(0, (CELL - icon.height) // 2)), icon)
        entries[path.relative_to(RESOURCES).as_posix()] = {"x": x, "y": y, "w": CELL, "h": CELL}

    sheet.save(OUTPUT / "atlas_0.png", optimize=True)
    manifest = json.dumps({"entries": entries}, indent=2)
    (OUTPUT / "manifest.json").write_text(manifest, encoding="utf8", newline="\n")
    print(f"{len(icons)} icons, {sheet.width}x{sheet.height}")


if __name__ == "__main__":
    main()
