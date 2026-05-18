#!/usr/bin/env python3
"""Resize battle orb PNGs to 128x128 (pixel-art friendly). Backs up originals to source_2048/."""
from __future__ import annotations

import shutil
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
ORB_DIR = ROOT / "assets" / "resources" / "battle" / "orbs"
BACKUP_DIR = ORB_DIR / "source_2048"
TARGET_SIZE = 128


def main() -> None:
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    files = sorted(ORB_DIR.glob("orb_[1-6].png"))
    if not files:
        raise SystemExit(f"No orb_1..orb_6.png in {ORB_DIR}")

    for src in files:
        backup = BACKUP_DIR / src.name
        if not backup.exists():
            shutil.copy2(src, backup)
            print(f"backup: {backup.name}")

        im = Image.open(src).convert("RGBA")
        w, h = im.size
        if w == TARGET_SIZE and h == TARGET_SIZE:
            print(f"skip (already {TARGET_SIZE}x{TARGET_SIZE}): {src.name}")
            continue

        # Nearest keeps hard pixel edges; best for pixel-art sources.
        out = im.resize((TARGET_SIZE, TARGET_SIZE), Image.Resampling.NEAREST)
        out.save(src, format="PNG", optimize=True)
        print(f"resized {src.name}: {w}x{h} -> {TARGET_SIZE}x{TARGET_SIZE}")

    print("done. Reopen Cocos Creator or delete library/temp, then rebuild.")


if __name__ == "__main__":
    main()
