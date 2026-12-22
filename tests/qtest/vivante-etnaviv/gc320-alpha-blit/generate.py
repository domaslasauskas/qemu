#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Regenerate the deterministic GC320 per-pixel source-over fixture."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SOURCE = RAM + 0x6000
DESTINATION = RAM + 0x4000
SOURCE_STRIDE = DEST_STRIDE = 32
WIDTH = HEIGHT = 8
RECT = (1, 1, 7, 7)


def words(data):
    return struct.pack("<{}I".format(len(data)), *data)


source = bytearray(SOURCE_STRIDE * HEIGHT)
destination = bytearray([0xA5] * (DEST_STRIDE * HEIGHT))
expected = bytearray(destination)
for y in range(HEIGHT):
    for x in range(WIDTH):
        alpha = (x * 29 + y * 17 + 31) & 0xff
        pixel = (alpha << 24) | ((0x30 + x * 7) << 16) | \
                ((0x50 + y * 9) << 8) | (0x20 + x + y)
        struct.pack_into("<I", source, y * SOURCE_STRIDE + x * 4, pixel)

left, top, right, bottom = RECT
for y in range(top, bottom):
    for x in range(left, right):
        src_x = x - left
        src_y = y - top
        src = struct.unpack_from("<I", source,
                                 src_y * SOURCE_STRIDE + src_x * 4)[0]
        dst = 0xFF102030
        struct.pack_into("<I", destination, y * DEST_STRIDE + x * 4, dst)
        sa = src >> 24
        out = 0
        for channel in range(3):
            s = (src >> (8 * channel)) & 0xff
            d = (dst >> (8 * channel)) & 0xff
            component = (s * sa + d * (255 - sa) + 127) // 255
            out |= component << (8 * channel)
        da = (dst >> 24) & 0xff
        out |= (sa + (da * (255 - sa) + 127) // 255) << 24
        struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, out)

state = [0] * 32
state[0] = SOURCE
state[1] = SOURCE_STRIDE
state[3] = 6                    # A8R8G8B8 source
state[10] = DESTINATION
state[11] = DEST_STRIDE
state[13] = (2 << 12) | 6      # BIT_BLT, A8R8G8B8 destination
state[23] = (1 << 20) | 0x0C  # source-copy ROP (disabled while blending)
state[24] = 0
state[25] = (HEIGHT << 16) | WIDTH

alpha_state = [
    1,                          # ALPHA_CONTROL.ENABLE at 0x127c
    (1 << 24) | (3 << 28),     # ONE, ONE_MINUS_SRC_ALPHA at 0x1280
]

command = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)]
command += state
if len(command) & 1:
    command.append(0)
command += [(1 << 27) | (len(alpha_state) << 16) | (0x127c // 4)]
command += alpha_state
if len(command) & 1:
    command.append(0)
command += [
    (1 << 27) | (1 << 16) | (0x12d0 // 4),
    1,                          # COLOR_MULTIPLY_MODES.SRC_PREMULTIPLY
]
if len(command) & 1:
    command.append(0)
command += [
    (4 << 27) | (1 << 8),     # DRAW_2D, one rectangle
    0,
    (top << 16) | left,
    (bottom << 16) | right,
    (1 << 27) | (1 << 16) | (0x3804 // 4),
    (1 << 5) | 5,              # FE completion event 5
    2 << 27,
    0,
]

(ROOT / "command.bin").write_bytes(words(command))
(ROOT / "source.bin").write_bytes(source)
(ROOT / "destination.bin").write_bytes(destination)
(ROOT / "expected.bin").write_bytes(expected)
print("wrote command, source, destination and expected 8x8 surfaces")
