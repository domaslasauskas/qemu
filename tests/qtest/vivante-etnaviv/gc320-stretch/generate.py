#!/usr/bin/env python3
"""Regenerate the deterministic GC320 STRETCH_BLT qtest fixture."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM_BASE = 0x10000000
SOURCE = RAM_BASE + 0x6000
DESTINATION = RAM_BASE + 0x4000
COMMAND = RAM_BASE + 0x1000
SOURCE_WIDTH = SOURCE_HEIGHT = 16
SOURCE_STRIDE = 64
DEST_WIDTH = DEST_HEIGHT = 8
DEST_STRIDE = 32
DEST_RECT = (1, 1, 7, 7)
STEP_X = STEP_Y = 3


def pack_words(words):
    return struct.pack("<{}I".format(len(words)), *words)


source = bytearray(SOURCE_STRIDE * SOURCE_HEIGHT)
for y in range(SOURCE_HEIGHT):
    for x in range(SOURCE_WIDTH):
        pixel = 0xFF000000 | ((x * 11) << 16) | ((y * 13) << 8) | (x + y)
        struct.pack_into("<I", source, y * SOURCE_STRIDE + x * 4, pixel)

expected = bytearray([0xA5] * (DEST_STRIDE * DEST_HEIGHT))
left, top, right, bottom = DEST_RECT
for y in range(top, bottom):
    for x in range(left, right):
        source_x = (x - left) * STEP_X
        source_y = (y - top) * STEP_Y
        pixel = struct.unpack_from("<I", source,
                                   source_y * SOURCE_STRIDE + source_x * 4)[0]
        struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, pixel)

state = [0] * 32
state[0] = SOURCE
state[1] = SOURCE_STRIDE
state[3] = 6                    # A8R8G8B8 source format
state[8] = STEP_X << 16         # STRETCH_FACTOR_LOW.X, exact integer step
state[9] = STEP_Y << 16         # STRETCH_FACTOR_HIGH.Y
state[10] = DESTINATION
state[11] = DEST_STRIDE
state[13] = (4 << 12) | 6       # STRETCH_BLT, A8R8G8B8 destination
state[23] = (1 << 20) | 0x0C   # ROP2 source copy
state[24] = 0                   # clip top-left (0, 0)
state[25] = (8 << 16) | 8       # clip bottom-right (8, 8)

words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)]
words.extend(state)
if len(words) & 1:
    words.append(0)
words.extend([
    (4 << 27) | (1 << 8),       # DRAW_2D, one rectangle, no inline data
    0,                           # align rectangle payload
    (top << 16) | left,
    (bottom << 16) | right,
    (1 << 27) | (1 << 16) | (0x3804 // 4),
    (1 << 5) | 5,                # EVENT 5 for GC320 completion IRQ
    2 << 27,                     # END
    0,
])

assert len(words) * 4 == 168
(ROOT / "command.bin").write_bytes(pack_words(words))
(ROOT / "source.bin").write_bytes(source)
(ROOT / "expected.bin").write_bytes(expected)
print("wrote 168-byte command, 1024-byte source and 256-byte expected surface")
