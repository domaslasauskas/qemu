#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate a deterministic GC320 dedicated 90-degree destination fixture."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SOURCE = RAM + 0x6000
DESTINATION = RAM + 0x4000
STRIDE = 32
WIDTH = HEIGHT = 8
RECT = (2, 1, 5, 3)
SRC_ORIGIN = (1, 2)


def words(data):
    return struct.pack("<{}I".format(len(data)), *data)


source = bytearray(STRIDE * HEIGHT)
destination = bytearray([0xA5] * (STRIDE * HEIGHT))
expected = bytearray(destination)
for y in range(HEIGHT):
    for x in range(WIDTH):
        pixel = 0xFF000000 | ((0x20 + y * 0x10) << 16) | \
                ((0x30 + x * 0x0d) << 8) | (0x40 + x + y * 3)
        struct.pack_into("<I", source, y * STRIDE + x * 4, pixel)

left, top, right, bottom = RECT
src_x, src_y = SRC_ORIGIN
for y in range(top, bottom):
    for x in range(left, right):
        pixel = struct.unpack_from(
            "<I", source,
            (src_y + y - top) * STRIDE + (src_x + x - left) * 4)[0]
        dest_x = WIDTH - 1 - y
        dest_y = x
        struct.pack_into("<I", expected, dest_y * STRIDE + dest_x * 4,
                         pixel)

state = [0] * 32
state[0] = SOURCE
state[1] = STRIDE
state[3] = 6
state[4] = (src_y << 16) | src_x
state[10] = DESTINATION
state[11] = STRIDE
state[12] = (1 << 16) | WIDTH
state[13] = (2 << 12) | 6
state[23] = (1 << 20) | 0x0C
state[25] = (HEIGHT << 16) | WIDTH

setup = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
if len(setup) & 1:
    setup.append(0)
setup += [(1 << 27) | (1 << 16) | (0x12b4 // 4), HEIGHT]
tail = [
    (4 << 27) | (1 << 8),
    0,
    (top << 16) | left,
    (bottom << 16) | right,
    (1 << 27) | (1 << 16) | (0x3804 // 4),
    (1 << 5) | 5,
    2 << 27,
    0,
]

(ROOT / "command.bin").write_bytes(words(setup + tail))
(ROOT / "resume.bin").write_bytes(words(tail))
(ROOT / "source.bin").write_bytes(source)
(ROOT / "destination.bin").write_bytes(destination)
(ROOT / "expected.bin").write_bytes(expected)
print("wrote 3x2 GC320 destination-rotation fixture with guarded transpose")
