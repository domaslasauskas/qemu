#!/usr/bin/env python3
"""Regenerate deterministic GC320 packed vertical-filter fixtures."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM_BASE = 0x10000000
SOURCE = RAM_BASE + 0x6000
DESTINATION = RAM_BASE + 0x4000
SOURCE_WIDTH = 8
SOURCE_HEIGHT = 16
SOURCE_STRIDE = SOURCE_WIDTH * 2
DEST_WIDTH = 8
DEST_HEIGHT = 8
DEST_STRIDE = DEST_WIDTH * 4
TARGET = (1, 1, 3, 6)
ORIGIN_Y = (4 << 16) | 0x4000


def pack_words(words):
    return struct.pack("<{}I".format(len(words)), *words)


def clamp(value, minimum, maximum):
    return max(minimum, min(maximum, value))


def yuv_pixel(y, u, v, bt709):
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


# Source rows vary both luma and shared pair chroma. Values outside nominal
# studio range exercise the documented clipping in both color matrices.
source = bytearray(SOURCE_STRIDE * SOURCE_HEIGHT)
for y in range(SOURCE_HEIGHT):
    for pair in range(SOURCE_WIDTH // 2):
        y0 = 38 + ((pair * 17 + y * 13) % 185)
        y1 = 47 + ((pair * 23 + y * 19) % 176)
        u = 58 + ((pair * 13 + y * 27) % 145)
        v = 44 + ((pair * 19 + y * 31) % 165)
        if pair == 1 and y == 5:
            y0, u, v = 5, 250, 5
        if pair == 0 and y == 9:
            y1 = 250
        struct.pack_into("BBBB", source, y * SOURCE_STRIDE + pair * 4,
                         y0, u, y1, v)

kernels = []
for phase in range(17):
    coefficients = [0] * 9
    if phase == 8:
        coefficients[4] = 0x1000
        coefficients[5] = 0x3000
    else:
        coefficients[4] = 0x4000
    kernels.extend(coefficients)


def source_pixel(x, y, uyvy, bt709):
    offset = y * SOURCE_STRIDE + (x // 2) * 4
    p0, p1, p2, p3 = source[offset:offset + 4]
    if uyvy:
        u, y0, v, y1 = p0, p1, p2, p3
    else:
        y0, u, y1, v = p0, p1, p2, p3
    return yuv_pixel(y0 if x % 2 == 0 else y1, u, v, bt709)


def expected_surface(uyvy, bt709):
    expected = bytearray([0xA5] * (DEST_STRIDE * DEST_HEIGHT))
    left, top, right, bottom = TARGET
    for y in range(top, bottom):
        center = (ORIGIN_Y >> 16) + (y - top)
        for x in range(left, right):
            accum = [0, 0, 0, 0]
            for tap, coefficient in enumerate(kernels[8 * 9:9 * 9]):
                pixel = source_pixel(x - left, center + tap - 4,
                                     uyvy, bt709)
                for channel in range(4):
                    accum[channel] += ((pixel >> (channel * 8)) & 0xff) * coefficient
            output = 0
            for channel, value in enumerate(accum):
                output |= clamp((value + 0x2000) >> 14, 0, 255) << (channel * 8)
            struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, output)
    return expected


def command(format_id, bt709):
    state = [0] * 37
    state[0] = SOURCE
    state[1] = SOURCE_STRIDE
    state[3] = (format_id << 24) | format_id
    state[8] = 0x10000
    state[9] = 0x10000
    state[10] = DESTINATION
    state[11] = DEST_STRIDE
    state[13] = (6 << 12) | 6  # VER_FILTER_BLT, A8R8G8B8
    state[23] = 0x0030CCCC
    state[25] = (DEST_HEIGHT << 16) | DEST_WIDTH
    left, top, right, bottom = TARGET
    words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
    windows = [
        0, (SOURCE_HEIGHT << 16) | SOURCE_WIDTH,
        0, ORIGIN_Y,
        (top << 16) | left, (bottom << 16) | right,
    ]
    words += [(1 << 27) | (len(windows) << 16) | (0x1298 // 4)] + windows
    if len(words) & 1:
        words.append(0)
    words += [(1 << 27) | (77 << 16) | (0x1800 // 4)]
    for index in range(77):
        low = kernels[index * 2] if index * 2 < len(kernels) else 0
        high = kernels[index * 2 + 1] if index * 2 + 1 < len(kernels) else 0
        words.append(low | (high << 16))
    words += [
        (1 << 27) | (1 << 16) | (0x12d8 // 4), int(bt709),
        (1 << 27) | (1 << 16) | (0x1294 // 4), 1,
        (1 << 27) | (1 << 16) | (0x3804 // 4), (1 << 5) | 5,
        2 << 27, 0,
    ]
    assert len(words) * 4 == 528
    return pack_words(words)


(ROOT / "source.bin").write_bytes(source)
for name, format_id, uyvy in (("yuy2", 7, False), ("uyvy", 8, True)):
    for matrix, bt709 in (("bt601", False), ("bt709", True)):
        (ROOT / f"command-{name}-{matrix}.bin").write_bytes(command(format_id, bt709))
        (ROOT / f"expected-{name}-{matrix}.bin").write_bytes(
            expected_surface(uyvy, bt709))
print("wrote packed source and YUY2/UYVY BT.601/BT.709 fixtures")
