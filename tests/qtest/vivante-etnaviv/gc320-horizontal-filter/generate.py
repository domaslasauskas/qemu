#!/usr/bin/env python3
"""Regenerate the deterministic GC320 horizontal-filter qtest fixture."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM_BASE = 0x10000000
SOURCE = RAM_BASE + 0x6000
DESTINATION = RAM_BASE + 0x4000
SOURCE_WIDTH = 16
SOURCE_HEIGHT = 2
SOURCE_STRIDE = SOURCE_WIDTH * 4
DEST_WIDTH = 8
DEST_HEIGHT = 4
DEST_STRIDE = DEST_WIDTH * 4
TARGET = (1, 1, 6, 3)
FACTOR_X = 0x10000       # 1.0 pixel, 15.16 fixed point
ORIGIN_X = (4 << 16) | 0x4000  # 4.25 pixels


def pack_words(words):
    return struct.pack("<{}I".format(len(words)), *words)


source = bytearray(SOURCE_STRIDE * SOURCE_HEIGHT)
for y in range(SOURCE_HEIGHT):
    for x in range(SOURCE_WIDTH):
        pixel = (0xD0000000 | (y * 0x00110000) |
                 (x * 0x00000503) | (x << 8) | y)
        struct.pack_into("<I", source, y * SOURCE_STRIDE + x * 4, pixel)

# Phase 8 weights the center and next pixel asymmetrically.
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
    for x in range(left, right):
        coordinate = ORIGIN_X + (x - left) * FACTOR_X
        phase = (coordinate >> 11) & 31
        assert phase <= 16
        center = coordinate >> 16
        coefficients = kernels[phase * 9:(phase + 1) * 9]
        channels = [0, 0, 0, 0]
        for tap, coefficient in enumerate(coefficients):
            coeff = coefficient if coefficient < 0x8000 else coefficient - 0x10000
            sample_x = center + tap - 4
            source_y = y - top
            pixel = struct.unpack_from("<I", source,
                                       source_y * SOURCE_STRIDE + sample_x * 4)[0]
            for channel in range(4):
                channels[channel] += ((pixel >> (channel * 8)) & 0xFF) * coeff
        output = 0
        for channel, accum in enumerate(channels):
            value = max(0, min(255, (accum + 0x2000) >> 14))
            output |= value << (channel * 8)
        struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, output)

state = [0] * 37
state[0] = SOURCE
state[1] = SOURCE_STRIDE
state[3] = 6                   # A8R8G8B8 source
state[8] = FACTOR_X
state[9] = 0x10000             # unit Y source step for horizontal filter            # horizontal 15.16 factor
state[10] = DESTINATION
state[11] = DEST_STRIDE
state[13] = (5 << 12) | 6      # HOR_FILTER_BLT, A8R8G8B8
state[23] = 0x0030CCCC         # ROP4, source copy
state[24] = 0
state[25] = (DEST_HEIGHT << 16) | DEST_WIDTH

words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)]
words.extend(state)
windows = [
    0, (SOURCE_HEIGHT << 16) | SOURCE_WIDTH,
    ORIGIN_X, 0,
    (top << 16) | left, (bottom << 16) | right,
]
words.extend([(1 << 27) | (len(windows) << 16) | (0x1298 // 4)])
words.extend(windows)
if len(words) & 1:
    words.append(0)
words.append((1 << 27) | (77 << 16) | (0x1800 // 4))
for index in range(77):
    low = kernels[index * 2] if index * 2 < len(kernels) else 0
    high = kernels[index * 2 + 1] if index * 2 + 1 < len(kernels) else 0
    words.append(low | (high << 16))
words.extend([
    (1 << 27) | (1 << 16) | (0x1294 // 4),  # VR_CONFIG start
    0,                                       # horizontal pass
    (1 << 27) | (1 << 16) | (0x3804 // 4),
    (1 << 5) | 5,                            # EVENT 5
    2 << 27,                                 # END
    0,
])

assert len(words) * 4 == 520
(ROOT / "command.bin").write_bytes(pack_words(words))
(ROOT / "source.bin").write_bytes(source)
(ROOT / "expected.bin").write_bytes(expected)
print("wrote 520-byte command, 128-byte source and 128-byte expected surface")
