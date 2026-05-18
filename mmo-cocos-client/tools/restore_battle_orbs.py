#!/usr/bin/env python3
"""Restore orb PNGs from source_2048 backups (128x128 nearest). No fringe stripping."""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
ORB_DIR = ROOT / "assets" / "resources" / "battle" / "orbs"
BACKUP_DIR = ORB_DIR / "source_2048"
TARGET = 128


def main() -> None:
    for i in range(1, 7):
        name = f"orb_{i}.png"
        src = BACKUP_DIR / name
        dst = ORB_DIR / name
        if not src.exists():
            raise SystemExit(f"missing backup: {src}")
        im = Image.open(src).convert("RGBA")
        if im.size != (TARGET, TARGET):
            im = im.resize((TARGET, TARGET), Image.Resampling.NEAREST)
        px = im.load()
        w, h = im.size
        for y in range(h):
            for x in range(w):
                if px[x, y][3] == 0:
                    px[x, y] = (0, 0, 0, 0)
        im.save(dst, format="PNG", optimize=True)
        print(f"restored: {name} <- source_2048")
    print("done. Run trim_orb_edges.py for green/blue only, then delete library/temp.")


if __name__ == "__main__":
    main()
