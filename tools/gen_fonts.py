#!/usr/bin/env python3
"""Generate TFT_eSPI VLW smooth-font C arrays for ArkOS.

Reads Poppins TTFs in tools/fonts/ and writes the bundled Aurora fonts.
Requires: pip install freetype-py
"""
from __future__ import annotations

import struct
import sys
from pathlib import Path

import freetype

ROOT = Path(__file__).resolve().parent.parent
FONT_DIR = ROOT / "tools" / "fonts"
OUT = ROOT / "src" / "desktops" / "Aurora" / "fonts" / "ark_fonts.h"

# Extra non-ASCII glyphs the UI uses on top of printable ASCII.
EXTRA_CHARS = "×•·…°—→"

# (ttf file, symbol tag, list of pixel sizes)
FONTS = [
    ("Poppins-Medium.ttf", "m", [10, 11, 12]),
    ("Poppins-SemiBold.ttf", "sb", [11, 12, 14, 16, 20, 22, 28, 32]),
]


def build_vlw(ttf: Path, px: int) -> bytes:
    face = freetype.Face(str(ttf))
    face.set_pixel_sizes(0, px)

    ascent = (face.size.ascender + 32) >> 6
    descent = (-face.size.descender + 32) >> 6

    charset = [chr(c) for c in range(0x21, 0x7F)]
    for ch in EXTRA_CHARS:
        if face.get_char_index(ord(ch)) != 0 and ch not in charset:
            charset.append(ch)

    glyphs = []  # (unicode, height, width, advance, top, left, bitmap bytes)
    for ch in charset:
        face.load_char(ch, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_NORMAL)
        g = face.glyph
        bm = g.bitmap
        w, h, pitch = bm.width, bm.rows, bm.pitch
        buf = bytes(bm.buffer)
        data = bytearray()
        for y in range(h):
            row = buf[y * pitch : y * pitch + w]
            data.extend(row)
            if len(row) < w:  # pad short final rows (should not happen for gray)
                data.extend(b"\x00" * (w - len(row)))
        adv = (g.advance.x + 32) >> 6
        top = g.bitmap_top
        left = g.bitmap_left
        glyphs.append((ord(ch), h, w, adv, top, left, bytes(data)))

    out = bytearray()
    # Header: gCount, version (11), size, mboxY, ascent, descent
    out += struct.pack(">6I", len(glyphs), 11, px, 0, ascent, descent)
    for uni, h, w, adv, top, left, _ in glyphs:
        out += struct.pack(">7i", uni, h, w, adv, top, left, 0)
    for _, _, _, _, _, _, data in glyphs:
        out += data

    font_name = f"Poppins {px}px"
    ps_name = f"Poppins-{px}"
    out += bytes([len(font_name)]) + font_name.encode("ascii")
    out += bytes([len(ps_name)]) + ps_name.encode("ascii")
    out += b"\x01"  # smoothed
    return bytes(out)


def main() -> int:
    symbols: list[tuple[str, bytes]] = []
    for ttf_name, tag, sizes in FONTS:
        ttf = FONT_DIR / ttf_name
        if not ttf.exists():
            print(f"missing font: {ttf}", file=sys.stderr)
            return 1
        for px in sizes:
            blob = build_vlw(ttf, px)
            symbols.append((f"ark_font_{tag}{px}", blob))
            print(f"  {ttf_name:<24} {px:>2}px -> {len(blob):>5} bytes")

    lines = [
        "#pragma once",
        "// Generated for Aurora by tools/gen_fonts.py - do not edit by hand.",
        "// Poppins (c) The Poppins Project Authors, SIL Open Font License 1.1",
        "#include <Arduino.h>",
        "",
    ]
    for name, blob in symbols:
        lines.append(f"static const uint8_t {name}[] PROGMEM = {{")
        for i in range(0, len(blob), 20):
            chunk = ", ".join(f"0x{b:02X}" for b in blob[i : i + 20])
            lines.append(f"    {chunk},")
        lines.append("};")
        lines.append("")
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text("\n".join(lines), encoding="utf-8")
    print(f"wrote {OUT} ({OUT.stat().st_size} bytes, {len(symbols)} fonts)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
