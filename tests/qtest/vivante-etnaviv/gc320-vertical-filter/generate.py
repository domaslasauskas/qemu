#!/usr/bin/env python3
"""Regenerate the deterministic GC320 vertical-filter qtest fixture."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM_BASE = 0x10000000
SOURCE = RAM_BASE + 0x6000
DESTINATION = RAM_BASE + 0x4000
SOURCE_WIDTH = 8
SOURCE_HEIGHT = 16
SOURCE_STRIDE = SOURCE_WIDTH * 4
DEST_WIDTH = 8
DEST_HEIGHT = 8
DEST_STRIDE = DEST_WIDTH * 4
TARGET = (1, 1, 3, 6)
FACTOR_Y = 0x10000
ORIGIN_Y = (4 << 16) | 0x4000


def pack_words(words):
    return struct.pack("<{}I".format(len(words)), *words)


source = bytearray(SOURCE_STRIDE * SOURCE_HEIGHT)
for y in range(SOURCE_HEIGHT):
    for x in range(SOURCE_WIDTH):
        pixel = (0xC0000000 | (y * 0x00070B13) | (x * 0x00000301) |
                 (x << 8) | y)
        struct.pack_into("<I", source, y * SOURCE_STRIDE + x * 4, pixel)

# The 17 stored rows contain nine signed 1.14 coefficients each. Phase 8
# selects an asymmetric 1/4 + 3/4 vertical two-tap kernel.
kernels = []
for phase in range(17):
    coeffs = [0] * 9
    if phase == 8:
        coeffs[4] = 0x1000
        coeffs[5] = 0x3000
    else:
        coeffs[4] = 0x4000
    kernels.extend(coeffs)

expected = bytearray([0xA5] * (DEST_STRIDE * DEST_HEIGHT))
left, top, right, bottom = TARGET
for y in range(top, bottom):
    center = (ORIGIN_Y >> 16) + (y - top)
    for x in range(left, right):
        source_x = x - left
        pixels = [
            struct.unpack_from("<I", source,
                               (center + tap - 4) * SOURCE_STRIDE +
                               source_x * 4)[0]
            for tap in range(9)
        ]
        coeffs = kernels[8 * 9:9 * 9]
        output = 0
        for channel in range(4):
            accum = sum(((pixel >> (channel * 8)) & 0xFF) * coefficient
                        for pixel, coefficient in zip(pixels, coeffs))
            value = max(0, min(255, (accum + 0x2000) >> 14))
            output |= value << (channel * 8)
        struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, output)

state = [0] * 37
state[0] = SOURCE
state[1] = SOURCE_STRIDE
state[3] = 6                   # A8R8G8B8 source
state[8] = 0x10000             # unity horizontal factor for vertical pass
state[9] = FACTOR_Y            # vertical 15.16 factor
state[10] = DESTINATION
state[11] = DEST_STRIDE
state[13] = (6 << 12) | 6      # VER_FILTER_BLT, A8R8G8B8
state[23] = 0x0030CCCC         # ROP4, source copy
state[24] = 0
state[25] = (DEST_HEIGHT << 16) | DEST_WIDTH

words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)]
words.extend(state)
windows = [
    0, (SOURCE_HEIGHT << 16) | SOURCE_WIDTH,
    0, ORIGIN_Y,
    (top << 16) | left, (bottom << 16) | right,
]
words.append((1 << 27) | (len(windows) << 16) | (0x1298 // 4))
words.extend(windows)
if len(words) & 1:
    words.append(0)
words.append((1 << 27) | (77 << 16) | (0x1800 // 4))
for index in range(77):
    low = kernels[index * 2] if index * 2 < len(kernels) else 0
    high = kernels[index * 2 + 1] if index * 2 + 1 < len(kernels) else 0
    words.append(low | (high << 16))
words.extend([
    (1 << 27) | (1 << 16) | (0x1294 // 4),
    1,                                       # vertical VR start
    (1 << 27) | (1 << 16) | (0x3804 // 4),
    (1 << 5) | 5,                            # EVENT 5
    2 << 27,                                 # END
    0,
])

assert len(words) * 4 == 520
(ROOT / "command.bin").write_bytes(pack_words(words))
(ROOT / "source.bin").write_bytes(source)
(ROOT / "expected.bin").write_bytes(expected)
print("wrote 520-byte command, 512-byte source and 256-byte expected surface")
