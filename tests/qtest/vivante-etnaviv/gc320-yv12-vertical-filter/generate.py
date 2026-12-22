#!/usr/bin/env python3
"""Regenerate deterministic GC320 YV12 vertical-filter fixtures."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM_BASE = 0x10000000
Y_ADDRESS = RAM_BASE + 0x6000
V_ADDRESS = RAM_BASE + 0x7000
U_ADDRESS = RAM_BASE + 0x8000
DESTINATION = RAM_BASE + 0x4000
Y_WIDTH = 8
Y_HEIGHT = 16
Y_STRIDE = 8
CHROMA_WIDTH = Y_WIDTH // 2
CHROMA_STRIDE = 4
DEST_WIDTH = 8
DEST_HEIGHT = 8
DEST_STRIDE = DEST_WIDTH * 4
TARGET = (1, 1, 3, 6)
ORIGIN_Y = (4 << 16) | 0x4000
FACTOR_Y = 0x10000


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


y_plane = bytearray(Y_STRIDE * Y_HEIGHT)
for y in range(Y_HEIGHT):
    for x in range(Y_WIDTH):
        value = 39 + ((x * 11 + y * 17) % 178)
        if (x, y) == (0, 5):
            value = 5
        elif (x, y) == (1, 9):
            value = 250
        y_plane[y * Y_STRIDE + x] = value

u_plane = bytearray(CHROMA_STRIDE * (Y_HEIGHT // 2))
v_plane = bytearray(CHROMA_STRIDE * (Y_HEIGHT // 2))
for y in range(Y_HEIGHT // 2):
    for x in range(CHROMA_WIDTH):
        u = 58 + ((x * 13 + y * 27) % 145)
        v = 44 + ((x * 19 + y * 31) % 165)
        if (x, y) == (0, 2):
            u, v = 250, 5
        u_plane[y * CHROMA_STRIDE + x] = u
        v_plane[y * CHROMA_STRIDE + x] = v

kernels = []
for phase in range(17):
    coefficients = [0] * 9
    if phase == 8:
        coefficients[4] = 0x1000
        coefficients[5] = 0x3000
    else:
        coefficients[4] = 0x4000
    kernels.extend(coefficients)


def expected_surface(bt709):
    expected = bytearray([0xA5] * (DEST_STRIDE * DEST_HEIGHT))
    left, top, right, bottom = TARGET
    for y in range(top, bottom):
        coordinate = ORIGIN_Y + (y - top) * FACTOR_Y
        phase = (coordinate >> 11) & 31
        center = coordinate >> 16
        for x in range(left, right):
            source_x = x - left
            accum = [0, 0, 0, 0]
            for tap, coefficient in enumerate(kernels[phase * 9:(phase + 1) * 9]):
                signed = coefficient if coefficient < 0x8000 else coefficient - 0x10000
                source_y = center + tap - 4
                pixel = yuv_pixel(
                    y_plane[source_y * Y_STRIDE + source_x],
                    u_plane[(source_y // 2) * CHROMA_STRIDE + source_x // 2],
                    v_plane[(source_y // 2) * CHROMA_STRIDE + source_x // 2],
                    bt709)
                for channel in range(4):
                    accum[channel] += ((pixel >> (channel * 8)) & 0xff) * signed
            output = 0
            for channel, value in enumerate(accum):
                output |= clamp((value + 0x2000) >> 14, 0, 255) << (channel * 8)
            struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, output)
    return expected


left, top, right, bottom = TARGET
state = [0] * 37
state[0] = Y_ADDRESS
state[1] = Y_STRIDE
state[3] = (15 << 24) | 15
state[8] = 0x10000
state[9] = FACTOR_Y
state[10] = DESTINATION
state[11] = DEST_STRIDE
state[13] = (6 << 12) | 6  # VER_FILTER_BLT, A8R8G8B8
state[23] = 0x0030CCCC
state[25] = (DEST_HEIGHT << 16) | DEST_WIDTH
state[33] = U_ADDRESS
state[34] = CHROMA_STRIDE
state[35] = V_ADDRESS
state[36] = CHROMA_STRIDE
words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
windows = [
    0, (Y_HEIGHT << 16) | Y_WIDTH,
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
    (1 << 27) | (1 << 16) | (0x12d8 // 4), 0,
    (1 << 27) | (1 << 16) | (0x1294 // 4), 1,
    (1 << 27) | (1 << 16) | (0x3804 // 4), (1 << 5) | 5,
    2 << 27, 0,
]
words_bt709 = words.copy()
words_bt709[-7] = 1
assert len(words) * 4 == 528
(ROOT / "command-bt601.bin").write_bytes(pack_words(words))
(ROOT / "command-bt709.bin").write_bytes(pack_words(words_bt709))
(ROOT / "y-plane.bin").write_bytes(y_plane)
(ROOT / "u-plane.bin").write_bytes(u_plane)
(ROOT / "v-plane.bin").write_bytes(v_plane)
(ROOT / "expected-bt601.bin").write_bytes(expected_surface(False))
(ROOT / "expected-bt709.bin").write_bytes(expected_surface(True))
print("wrote YV12 BT.601/BT.709 commands and 256-byte expected surfaces")
