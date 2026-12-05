#!/usr/bin/env python3
"""Checks the head and gear anchors in src/c/sprite_anchors.h against the images.

Run from the repo root: python3 -I tests/test_sprite_anchors.py
"""

import re
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "src" / "c" / "sprite_anchors.h"
IMAGES = ROOT / "resources" / "images"
BREEDS = ["orange", "tuxedo", "siamese", "void"]
# One breed's images in the order sprites.c's CAT_ROW lists them.
CAT_ROW = ([f"walk_{f}" for f in range(4)] + [f"walk_left_{f}" for f in range(4)]
           + ["idle_0", "idle_1", "idle_left_0", "idle_left_1"]
           + ["distressed_0", "distressed_1", "sleep_0", "sleep_1", "charging_0", "charging_1"])
GRID_W = 24
SCALE = 2
POINT = r"\{\s*(-?\d+)\s*,\s*(-?\d+)\s*\}"


def alpha(name):
    return Image.open(IMAGES / name).convert("RGBA").getchannel("A")


def opaque(mask, x, y):
    return 0 <= x * SCALE < mask.width and 0 <= y * SCALE < mask.height \
        and mask.getpixel((x * SCALE, y * SCALE)) == 255


def transparent(mask, x, y):
    return mask.getpixel((x * SCALE, y * SCALE)) == 0


def check_heads(anchors, failures):
    for breed in BREEDS:
        for name, (x, y) in zip(CAT_ROW, anchors):
            filename = f"cat_{breed}_{name}.png"
            mask = alpha(filename)
            if not opaque(mask, x, y):
                failures.append(f"{filename}: head anchor ({x}, {y}) isn't opaque")
            elif y > 0 and not transparent(mask, x, y - 1):
                failures.append(f"{filename}: the cell above head anchor ({x}, {y}) isn't clear")
    for i, name in enumerate(CAT_ROW):
        if "_left_" in name:
            twin = CAT_ROW.index(name.replace("_left", ""))
            (x, y), (tx, ty) = anchors[i], anchors[twin]
            if (x, y) != (GRID_W - 1 - tx, ty):
                failures.append(f"{name}: head anchor ({x}, {y}) doesn't mirror "
                                f"{CAT_ROW[twin]}'s ({tx}, {ty})")


def check_gear(text, failures):
    """Each gear anchor is an opaque cell on its image's bottom row."""
    for label, filenames in (("HAT_ANCHOR", ["gear_hat.png", "gear_hat_left.png"]),
                             ("UMBRELLA_ANCHOR", ["gear_umbrella.png"])):
        match = re.search(label + r"\s*=\s*" + POINT, text)
        if not match:
            failures.append(f"{label} is missing")
            continue
        x, y = int(match.group(1)), int(match.group(2))
        for filename in filenames:
            mask = alpha(filename)
            # The left-facing hat is the right-facing one mirrored.
            ax = mask.width // SCALE - 1 - x if "_left" in filename else x
            if not opaque(mask, ax, y) or y != mask.height // SCALE - 1:
                failures.append(f"{filename}: anchor ({ax}, {y}) isn't opaque on the bottom row")


def pieces(mask):
    """How many separate pieces an image's opaque cells make, touching corners
    included."""
    cells = {(x, y) for y in range(mask.height // SCALE) for x in range(mask.width // SCALE)
             if opaque(mask, x, y)}
    count = 0
    while cells:
        count += 1
        stack = [cells.pop()]
        while stack:
            x, y = stack.pop()
            for near in [(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)]:
                if near in cells:
                    cells.remove(near)
                    stack.append(near)
    return count


def check_zzz(text, failures):
    """The sleeping cat's Zzz is a sprite of its own, drawn over its gear: each
    sleep frame is one piece with no Zzz floating in it, and fits it at its origin."""
    table = re.search(r"ZZZ_ORIGINS\[[^\]]*\]\s*=\s*\{(.*?)\};", text, re.S)
    origins = [(int(x), int(y)) for x, y in re.findall(POINT, table.group(1))] if table else []
    if len(origins) != 2:
        failures.append(f"expected 2 ZZZ_ORIGINS, found {len(origins)}")
        return
    zzz_w = alpha("zzz.png").width // SCALE
    for frame, (x, y) in enumerate(origins):
        if x < 0 or y < 0 or x + zzz_w > GRID_W:
            failures.append(f"ZZZ_ORIGINS[{frame}] ({x}, {y}) puts the Zzz outside the cat image")
    for breed in BREEDS:
        for frame in range(2):
            filename = f"cat_{breed}_sleep_{frame}.png"
            if pieces(alpha(filename)) != 1:
                failures.append(f"{filename}: a Zzz is drawn into the cat")


def main():
    if not HEADER.exists():
        print(f"FAIL {HEADER.relative_to(ROOT)} doesn't exist")
        return 1
    text = HEADER.read_text()
    table = re.search(r"CAT_HEAD_ANCHORS\[[^\]]*\]\s*=\s*\{(.*?)\};", text, re.S)
    anchors = [(int(x), int(y)) for x, y in re.findall(POINT, table.group(1))] if table else []
    if len(anchors) != len(CAT_ROW):
        print(f"FAIL expected {len(CAT_ROW)} CAT_HEAD_ANCHORS, found {len(anchors)}")
        return 1
    failures = []
    check_heads(anchors, failures)
    check_gear(text, failures)
    check_zzz(text, failures)
    for failure in failures:
        print(f"FAIL {failure}")
    if failures:
        return 1
    print("sprite anchors: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
