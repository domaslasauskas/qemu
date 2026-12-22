#!/usr/bin/env python3
"""Regenerate deterministic GC320 packed UYVY filter fixtures."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM_BASE = 0x10000000
SOURCE = RAM_BASE + 0x6000
DESTINATION = RAM_BASE + 0x4000
WIDTH = 16
HEIGHT = 4
SOURCE_STRIDE = WIDTH * 2
DEST_WIDTH = 8
DEST_HEIGHT = 4
DEST_STRIDE = DEST_WIDTH * 4
TARGET = (1, 0, 6, 4)
FACTOR_X = 0x10000
ORIGIN_X = (4 << 16) | 0x4000


def pack_words(words):
    return struct.pack("<{}I".format(len(words)), *words)


def clamp(value, minimum, maximum):
    return max(minimum, min(maximum, value))


def yuv_pixel(y, u, v, bt709=False):
    a = clamp(y, 16, 235) - 16
    b = clamp(u, 16, 240) - 128
    c = clamp(v, 16, 240) - 128
    red = clamp((298 * a + (461 if bt709 else 410) * c + 128) >> 8,
                0, 255)
    green = clamp((298 * a - (55 if bt709 else 101) * b -
                   (137 if bt709 else 209) * c + 128) >> 8, 0, 255)
    blue = clamp((298 * a + (543 if bt709 else 519) * b + 128) >> 8,
                 0, 255)
    return 0xff000000 | (red << 16) | (green << 8) | blue


# Packed pairs are Cb, Y0, Cr, Y1. Chroma varies by pair and row.
source = bytearray(SOURCE_STRIDE * HEIGHT)
for y in range(HEIGHT):
    for pair in range(WIDTH // 2):
        y0 = 42 + ((pair * 17 + y * 13) % 175)
        y1 = 49 + ((pair * 23 + y * 19) % 168)
        if (pair, y) == (2, 0):
            y0 = 5
        elif (pair, y) == (2, 2):
            y1 = 250
        u = 64 + ((pair * 13 + y * 27) % 130)
        v = 48 + ((pair * 19 + y * 31) % 150)
        if (pair, y) == (2, 0):
            u, v = 250, 5
        struct.pack_into("BBBB", source, y * SOURCE_STRIDE + pair * 4,
                         u, y0, v, y1)

kernels = []
for phase in range(17):
    coeffs = [0] * 9
    if phase == 8:
        coeffs[4] = 0x1000
        coeffs[5] = 0x3000
    else:
        coeffs[4] = 0x4000
    kernels.extend(coeffs)


def source_pixel(x, y, bt709=False):
    offset = y * SOURCE_STRIDE + (x // 2) * 4
    u, y0, v, y1 = source[offset:offset + 4]
    return yuv_pixel(y0 if x % 2 == 0 else y1, u, v, bt709)


def expected_surface(bt709=False):
    expected = bytearray([0xA5] * (DEST_STRIDE * DEST_HEIGHT))
    left, top, right, bottom = TARGET
    for y in range(top, bottom):
        for x in range(left, right):
            coordinate = ORIGIN_X + (x - left) * FACTOR_X
            phase = (coordinate >> 11) & 31
            center = coordinate >> 16
            accum = [0, 0, 0, 0]
            for tap, coefficient in enumerate(kernels[phase * 9:(phase + 1) * 9]):
                signed = coefficient if coefficient < 0x8000 else coefficient - 0x10000
                pixel = source_pixel(center + tap - 4, y, bt709)
                for channel in range(4):
                    accum[channel] += ((pixel >> (channel * 8)) & 0xff) * signed
            output = 0
            for channel, value in enumerate(accum):
                output |= clamp((value + 0x2000) >> 14, 0, 255) << (channel * 8)
            struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, output)
    return expected


left, top, right, bottom = TARGET
state = [0] * 37
state[0] = SOURCE
state[1] = SOURCE_STRIDE
state[3] = (8 << 24) | 8          # packed UYVY source and PE format
state[8] = FACTOR_X
state[9] = 0x10000             # unit Y source step for horizontal filter
state[10] = DESTINATION
state[11] = DEST_STRIDE
state[13] = (5 << 12) | 6        # HOR_FILTER_BLT, A8R8G8B8
state[23] = 0x0030CCCC            # ROP4, source copy
state[25] = (DEST_HEIGHT << 16) | DEST_WIDTH
windows = [
    0, (HEIGHT << 16) | WIDTH,
    ORIGIN_X, 0,
    (top << 16) | left, (bottom << 16) | right,
]
words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
words += [(1 << 27) | (len(windows) << 16) | (0x1298 // 4)] + windows
if len(words) & 1:
    words.append(0)
words += [(1 << 27) | (77 << 16) | (0x1800 // 4)]
for index in range(77):
    low = kernels[index * 2] if index * 2 < len(kernels) else 0
    high = kernels[index * 2 + 1] if index * 2 + 1 < len(kernels) else 0
    words.append(low | (high << 16))
words += [
    (1 << 27) | (1 << 16) | (0x12d8 // 4), 0,
    (1 << 27) | (1 << 16) | (0x1294 // 4), 0,
    (1 << 27) | (1 << 16) | (0x3804 // 4), (1 << 5) | 5,
    2 << 27, 0,
]
words_bt709 = words.copy()
words_bt709[-7] = 1
assert len(words) * 4 == 528
(ROOT / "command.bin").write_bytes(pack_words(words))
(ROOT / "command-bt709.bin").write_bytes(pack_words(words_bt709))
(ROOT / "uyvy.bin").write_bytes(source)
(ROOT / "expected.bin").write_bytes(expected_surface())
(ROOT / "expected-bt709.bin").write_bytes(expected_surface(True))
print("wrote BT.601/BT.709 commands and 128-byte expected surfaces")
