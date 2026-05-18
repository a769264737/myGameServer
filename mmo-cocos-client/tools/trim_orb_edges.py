#!/usr/bin/env python3
"""
Only green (orb_2) and blue (orb_3): remove white/cyan pixels touching transparency.
Does NOT shrink, flatten highlights, or touch other colors.
"""
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
ORB_DIR = ROOT / "assets" / "resources" / "battle" / "orbs"
ONLY_IDS = (2, 3)
NEIGHBOR_R = 2


def has_transparent_neighbor(px, w: int, h: int, x: int, y: int) -> bool:
    for dy in range(-NEIGHBOR_R, NEIGHBOR_R + 1):
        for dx in range(-NEIGHBOR_R, NEIGHBOR_R + 1):
            if dx == 0 and dy == 0:
                continue
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h and px[nx, ny][3] == 0:
                return True
    return False


def is_edge_white_halo(r: int, g: int, b: int) -> bool:
    """True white / gray padding next to alpha hole."""
    if r >= 248 and g >= 248 and b >= 248:
        return True
    hi = max(r, g, b)
    lo = min(r, g, b)
    return hi >= 230 and (hi - lo) <= 20


def is_edge_cyan_halo(r: int, g: int, b: int) -> bool:
    """Mint ring on green/blue AI art at transparency border only."""
    if r >= 200 and g >= 248 and b >= 245:
        return True
    if r >= 185 and g >= 245 and b >= 248:
        return True
    return False


def strip_border_halo(im: Image.Image) -> Image.Image:
    im = im.convert("RGBA")
    px = im.load()
    w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            if not has_transparent_neighbor(px, w, h, x, y):
                continue
            if is_edge_white_halo(r, g, b) or is_edge_cyan_halo(r, g, b):
                px[x, y] = (0, 0, 0, 0)
    w, h = im.size
    for y in range(h):
        for x in range(w):
            if px[x, y][3] == 0:
                px[x, y] = (0, 0, 0, 0)
    return im


def main() -> None:
    for orb_id in ONLY_IDS:
        path = ORB_DIR / f"orb_{orb_id}.png"
        im = Image.open(path)
        out = strip_border_halo(im)
        out.save(path, format="PNG", optimize=True)
        print(f"edge-trim: {path.name}")
    print("done (orb_2, orb_3 only). Delete library/temp and rebuild.")


if __name__ == "__main__":
    main()
