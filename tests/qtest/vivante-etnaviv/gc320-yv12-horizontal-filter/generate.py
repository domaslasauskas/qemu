#!/usr/bin/env python3
"""Regenerate the deterministic GC320 YV12 filter qtest fixture."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM_BASE = 0x10000000
Y_ADDRESS = RAM_BASE + 0x6000
V_ADDRESS = RAM_BASE + 0x7000
U_ADDRESS = RAM_BASE + 0x8000
DESTINATION = RAM_BASE + 0x4000
Y_WIDTH = 16
Y_HEIGHT = 4
Y_STRIDE = 16
CHROMA_WIDTH = Y_WIDTH // 2
CHROMA_STRIDE = 8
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


def yv12_pixel(y, u, v, bt709=False):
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
        value = 42 + ((x * 11 + y * 17) % 175)
        if (x, y) == (4, 0):
            value = 5                  # exercise low luma clamp
        elif (x, y) == (4, 2):
            value = 250                # exercise high luma clamp
        y_plane[y * Y_STRIDE + x] = value

# YV12 stores V before U after the luma plane. The GPU registers receive the
# corresponding U and V addresses, so the stream programs them in reverse.
v_plane = bytearray(CHROMA_STRIDE * (Y_HEIGHT // 2))
u_plane = bytearray(CHROMA_STRIDE * (Y_HEIGHT // 2))
for y in range(Y_HEIGHT // 2):
    for x in range(CHROMA_WIDTH):
        v = 48 + ((x * 19 + y * 31) % 150)
        u = 64 + ((x * 13 + y * 27) % 130)
        if (x, y) == (2, 0):
            u, v = 250, 5             # exercise both chroma clamps
        u_plane[y * CHROMA_STRIDE + x] = u
        v_plane[y * CHROMA_STRIDE + x] = v

kernels = []
for phase in range(17):
    coeffs = [0] * 9
    if phase == 8:
        coeffs[4] = 0x1000
        coeffs[5] = 0x3000
    else:
        coeffs[4] = 0x4000
    kernels.extend(coeffs)

def expected_surface(bt709=False):
    expected = bytearray([0xA5] * (DEST_STRIDE * DEST_HEIGHT))
    left, top, right, bottom = TARGET
    for y in range(top, bottom):
        for x in range(left, right):
            coordinate = ORIGIN_X + (x - left) * FACTOR_X
            phase = (coordinate >> 11) & 31
            center = coordinate >> 16
            accum = [0, 0, 0, 0]
            for tap, coefficient in enumerate(
                    kernels[phase * 9:(phase + 1) * 9]):
                signed = coefficient if coefficient < 0x8000 else coefficient - 0x10000
                sample_x = center + tap - 4
                sample_y = y
                pixel = yv12_pixel(
                    y_plane[sample_y * Y_STRIDE + sample_x],
                    u_plane[(sample_y // 2) * CHROMA_STRIDE + sample_x // 2],
                    v_plane[(sample_y // 2) * CHROMA_STRIDE + sample_x // 2],
                    bt709,
                )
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
state[3] = (15 << 24) | 15    # YV12 source/PE10 formats
state[8] = FACTOR_X
state[9] = 0x10000             # unit Y source step for horizontal filter
state[10] = DESTINATION
state[11] = DEST_STRIDE
state[13] = (5 << 12) | 6     # HOR_FILTER_BLT, A8R8G8B8
state[23] = 0x0030CCCC        # ROP4, source copy
state[25] = (DEST_HEIGHT << 16) | DEST_WIDTH
state[33] = U_ADDRESS
state[34] = CHROMA_STRIDE
state[35] = V_ADDRESS
state[36] = CHROMA_STRIDE

words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)]
words.extend(state)
windows = [
    0, (Y_HEIGHT << 16) | Y_WIDTH,
    ORIGIN_X, 0,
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
    (1 << 27) | (1 << 16) | (0x12d8 // 4),
    0,                                       # BT.601 PE control
    (1 << 27) | (1 << 16) | (0x1294 // 4),
    0,                                       # horizontal VR start
    (1 << 27) | (1 << 16) | (0x3804 // 4),
    (1 << 5) | 5,                            # EVENT 5
    2 << 27,                                 # END
    0,
])

words_bt709 = words.copy()
words_bt709[-7] = 1
expected = expected_surface()
expected_bt709 = expected_surface(bt709=True)
assert expected != expected_bt709

assert len(words) * 4 == 528
(ROOT / "command.bin").write_bytes(pack_words(words))
(ROOT / "command-bt709.bin").write_bytes(pack_words(words_bt709))
(ROOT / "y-plane.bin").write_bytes(y_plane)
(ROOT / "v-plane.bin").write_bytes(v_plane)
(ROOT / "u-plane.bin").write_bytes(u_plane)
(ROOT / "expected.bin").write_bytes(expected)
(ROOT / "expected-bt709.bin").write_bytes(expected_bt709)
print("wrote BT.601/BT.709 commands and 128-byte expected surfaces")
