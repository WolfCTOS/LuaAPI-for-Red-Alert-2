#!/usr/bin/env python3
"""Transplants Phobos' sidebar icons into a game.fnt that lacks them.

Phobos' power-delta and harvester counters draw their labels with the
Unicode glyphs U+26A1 (lightning), U+26CF (pickaxe), U+274C (cross mark,
blackout label) and U+231A (watch, tooltip time). Vanilla fonts — and the
Russian localization font in particular — have no glyphs for them, so the
sidebar shows a red X placeholder instead of the icons.

This script copies those glyph bitmaps from the Phobos improved font
(PhobosSupplementaries/ImprovedFont/game.fnt, different symbol stride —
bitmaps are re-encoded into the target font's format) into the target
font by appending new symbols and extending its Unicode table. Existing
glyphs are untouched; the operation is idempotent.

Dry run by default; pass --apply to write (a .bak-icons backup of the
original font is kept next to it).

Usage:
    python transplant_phobos_icons.py --improved <path-to-improved-game.fnt> [--font <path>] [--apply]
"""
import argparse
import shutil
import struct
import sys

ICON_CODEPOINTS = [0x26A1, 0x26CF, 0x274C, 0x231A]
TABLE_OFFSET = 0x1C
DATA_OFFSET = 0x2001C


def parse_font(data):
    if data[:4] != b"fonT":
        raise ValueError("not a Westwood bitfont (missing fonT header)")
    _ideo, stride, lines, _height, count, symsize = struct.unpack_from("<IIIIII", data, 4)
    return {"stride": stride, "lines": lines, "count": count, "symsize": symsize}


def glyph_bitmap(data, hdr, cp):
    """Returns (width, [row strings]) for a codepoint, or None if unmapped."""
    value = struct.unpack_from("<H", data, TABLE_OFFSET + cp * 2)[0]
    if value == 0:
        return None
    base = DATA_OFFSET + (value - 1) * hdr["symsize"]
    width = data[base]
    rows = []
    for y in range(hdr["lines"]):
        row = data[base + 1 + y * hdr["stride"]: base + 1 + (y + 1) * hdr["stride"]]
        rows.append("".join("#" if (row[x // 8] >> (7 - x % 8)) & 1 else "." for x in range(width)))
    return width, rows


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--font", default="game.fnt", help="target font to patch (default: ./game.fnt)")
    ap.add_argument("--improved", required=True, help="Phobos improved game.fnt to take glyphs from")
    ap.add_argument("--apply", action="store_true", help="write changes (default: dry run)")
    args = ap.parse_args()

    target = open(args.font, "rb").read()
    thdr = parse_font(target)
    improved = open(args.improved, "rb").read()
    ihdr = parse_font(improved)
    print(f"target:   stride={thdr['stride']} lines={thdr['lines']} count={thdr['count']} symsize={thdr['symsize']}")
    print(f"improved: stride={ihdr['stride']} lines={ihdr['lines']} count={ihdr['count']} symsize={ihdr['symsize']}")

    glyphs = {}
    for cp in ICON_CODEPOINTS:
        src = glyph_bitmap(improved, ihdr, cp)
        dst = glyph_bitmap(target, thdr, cp)
        print(f"U+{cp:04X}: improved={'present' if src else 'MISSING'} target={'present' if dst else 'missing'}")
        if src and not dst:
            glyphs[cp] = src

    if not glyphs:
        print("nothing to transplant")
        return 0
    if not args.apply:
        print("dry run only (pass --apply to write)")
        return 0

    assert thdr["symsize"] == 1 + thdr["stride"] * thdr["lines"], "unexpected target symbol layout"
    assert len(target) == DATA_OFFSET + thdr["count"] * thdr["symsize"], "target length != header + symbols"

    backup = args.font + ".bak-icons"
    shutil.copy2(args.font, backup)
    print("backup:", backup)

    data = bytearray(target)
    count = thdr["count"]
    for cp, (width, rows) in glyphs.items():
        assert width <= thdr["stride"] * 8 and len(rows) <= thdr["lines"], f"glyph U+{cp:04X} does not fit target symbols"
        sym = bytearray(thdr["symsize"])
        sym[0] = width
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if ch == "#":
                    sym[1 + y * thdr["stride"] + x // 8] |= 1 << (7 - x % 8)
        data += sym
        struct.pack_into("<H", data, TABLE_OFFSET + cp * 2, count + 1)
        print(f"U+{cp:04X}: appended as symbol index {count}")
        count += 1

    struct.pack_into("<I", data, 0x14, count)
    open(args.font, "wb").write(data)
    print(f"written {args.font}: new count {count}, length {len(data)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
