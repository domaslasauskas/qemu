#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate bounded GC320 overlapping BIT_BLT copy workloads."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SURFACE = RAM + 0x4000
STRIDE_PIXELS = 8
HEIGHT = 8

FORMATS = {
    "x8r8g8b8": (5, 4, lambda x, y: 0xff000000 | (y << 12) | x),
    "a8r8g8b8": (6, 4, lambda x, y: (((x + y) & 255) << 24) |
                 (0x123400 | (y << 4) | x)),
    "r5g6b5": (4, 2, lambda x, y: (((x + 3 * y) & 31) << 11) |
               (((3 * x + 5 * y) & 63) << 5) | ((7 * x + y) & 31)),
    "a4r4g4b4": (1, 2, lambda x, y: (((x + y) & 15) << 12) |
                 (((2 * x + y) & 15) << 8) | (((x + 3 * y) & 15) << 4) |
                 ((5 * x + y) & 15)),
    "a1r5g5b5": (3, 2, lambda x, y: (((x + y) & 1) << 15) |
                 (((x + 2 * y) & 31) << 10) | (((3 * x + y) & 31) << 5) |
                 ((x + 5 * y) & 31)),
}
DIRECTIONS = {
    "right": ((1, 1, 7, 7), (0, 0)),
    "left": ((0, 1, 6, 7), (1, 0)),
    "down": ((1, 1, 7, 7), (1, 0)),
    "up": ((1, 0, 7, 6), (1, 1)),
}


def pack_words(values):
    return struct.pack("<{}I".format(len(values)), *values)


for fmt_name, (fmt, pixel_bytes, make_pixel) in FORMATS.items():
    for direction, (rect, origin) in DIRECTIONS.items():
        output = ROOT / fmt_name / direction
        output.mkdir(parents=True, exist_ok=True)
        stride = STRIDE_PIXELS * pixel_bytes
        surface = bytearray(stride * HEIGHT)
        expected = bytearray(surface)
        for y in range(HEIGHT):
            for x in range(STRIDE_PIXELS):
                value = make_pixel(x, y)
                struct.pack_into("<H" if pixel_bytes == 2 else "<I",
                                 surface, y * stride + x * pixel_bytes, value)

        left, top, right, bottom = rect
        origin_x, origin_y = origin
        expected[:] = surface
        for y in range(top, bottom):
            for x in range(left, right):
                sx = origin_x + x - left
                sy = origin_y + y - top
                value = struct.unpack_from(
                    "<H" if pixel_bytes == 2 else "<I", surface,
                    sy * stride + sx * pixel_bytes)[0]
                struct.pack_into("<H" if pixel_bytes == 2 else "<I",
                                 expected, y * stride + x * pixel_bytes, value)

        state = [0] * 32
        state[0] = SURFACE
        state[1] = stride
        state[3] = fmt
        state[4] = origin_y << 16 | origin_x
        state[10] = SURFACE
        state[11] = stride
        state[13] = (2 << 12) | fmt
        state[23] = (1 << 20) | 0x0c
        state[24] = 0
        state[25] = HEIGHT << 16 | STRIDE_PIXELS
        setup = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
        if len(setup) & 1:
            setup.append(0)
        tail = [
            (4 << 27) | (1 << 8), 0,
            (top << 16) | left, (bottom << 16) | right,
            (1 << 27) | (1 << 16) | (0x3804 // 4), (1 << 5) | 5,
            2 << 27, 0,
        ]
        for name, payload in (
                ("command.bin", pack_words(setup + tail)),
                ("resume.bin", pack_words(tail)),
                ("initial.bin", surface),
                ("expected.bin", expected)):
            (output / name).write_bytes(payload)
        print(f"wrote overlapping GC320 BIT_BLT fixture: {fmt_name}/{direction}")
