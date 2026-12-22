#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate bounded GC320 90-degree source rotation fixtures by format."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SOURCE = RAM + 0x6000
DESTINATION = RAM + 0x4000
WIDTH = HEIGHT = 8
RECT = (2, 2, 4, 5)
SRC_ORIGIN = (1, 1)


def color_x8(x, y):
    return 0x20000000 | ((0x20 + y * 0x10) << 16) | \
        ((0x30 + x * 0x0d) << 8) | (0x40 + x + y * 3)


def color_a8(x, y):
    return 0xa0000000 | ((0x20 + y * 0x10) << 16) | \
        ((0x30 + x * 0x0d) << 8) | (0x40 + x + y * 3)


def color_565(x, y):
    return (((3 + x + y) & 31) << 11) | \
        (((11 + x * 3 + y * 5) & 63) << 5) | ((7 + x * 2 + y) & 31)


def color_4444(x, y):
    return (0xf << 12) | (((2 + x + y) & 15) << 8) | \
        (((4 + x * 2 + y) & 15) << 4) | ((6 + x + y * 3) & 15)


def color_1555(x, y):
    return (((x + y) & 1) << 15) | (((3 + x + y) & 31) << 10) | \
        (((7 + x * 2 + y) & 31) << 5) | ((11 + x + y * 3) & 31)


FORMATS = {
    "x8r8g8b8": (5, 4, color_x8),
    "a8r8g8b8": (6, 4, color_a8),
    "r5g6b5": (4, 2, color_565),
    "a4r4g4b4": (1, 2, color_4444),
    "a1r5g5b5": (3, 2, color_1555),
}


def words(data):
    return struct.pack("<{}I".format(len(data)), *data)


for name, (format_code, pixel_bytes, color) in FORMATS.items():
    output = ROOT / name
    output.mkdir(parents=True, exist_ok=True)
    stride = WIDTH * pixel_bytes
    surface_size = stride * HEIGHT
    source = bytearray(surface_size)
    destination = bytearray([0xa5] * surface_size)
    expected = bytearray(destination)
    pack_format = "<I" if pixel_bytes == 4 else "<H"
    for y in range(HEIGHT):
        for x in range(WIDTH):
            struct.pack_into(pack_format, source, y * stride + x * pixel_bytes,
                             color(x, y))

    left, top, right, bottom = RECT
    src_x, src_y = SRC_ORIGIN
    for y in range(top, bottom):
        for x in range(left, right):
            sx = src_x + y - top
            sy = src_y + right - left - 1 - (x - left)
            pixel = struct.unpack_from(
                pack_format, source, sy * stride + sx * pixel_bytes)[0]
            struct.pack_into(pack_format, expected,
                             y * stride + x * pixel_bytes, pixel)

    state = [0] * 32
    state[0] = SOURCE
    state[1] = stride
    state[2] = (1 << 16) | WIDTH
    state[3] = format_code
    state[4] = (src_y << 16) | src_x
    state[10] = DESTINATION
    state[11] = stride
    state[13] = (2 << 12) | format_code
    state[23] = (1 << 20) | 0x0c
    state[25] = (HEIGHT << 16) | WIDTH

    setup = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
    if len(setup) & 1:
        setup.append(0)
    setup += [(1 << 27) | (1 << 16) | (0x12b8 // 4), HEIGHT]
    tail = [
        (4 << 27) | (1 << 8), 0,
        (top << 16) | left, (bottom << 16) | right,
        (1 << 27) | (1 << 16) | (0x3804 // 4), (1 << 5) | 5,
        2 << 27, 0,
    ]
    for filename, payload in (
            ("command.bin", words(setup + tail)),
            ("resume.bin", words(tail)),
            ("source.bin", source),
            ("destination.bin", destination),
            ("expected.bin", expected)):
        (output / filename).write_bytes(payload)

print("wrote five guarded GC320 source ROT90 format fixtures")
