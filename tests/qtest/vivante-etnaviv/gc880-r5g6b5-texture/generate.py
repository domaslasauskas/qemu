#!/usr/bin/env python3
"""Generate a 1x1 GC880 R5G6B5 texel in a 4x4 tiled allocation."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
TEXEL = 0xA6B3
# HALIGN=16 pads width to 16; GC880's base tile is 4x4 texels.
texture = bytearray(16 * 4 * 2)
texture[0:2] = struct.pack("<H", TEXEL)
(ROOT / "texture.bin").write_bytes(texture)

r = (TEXEL >> 11) & 0x1F
g = (TEXEL >> 5) & 0x3F
b = TEXEL & 0x1F
pixel = (0xFF << 24) | (round(r * 255 / 31) << 16) | \
        (round(g * 255 / 63) << 8) | round(b * 255 / 31)
expected = struct.pack("<I", pixel)
(ROOT / "expected-rgba.bin").write_bytes(expected)
print(f"texture_bytes={len(texture)} texel=0x{TEXEL:04x} "
      f"expected=0x{pixel:08x}")
