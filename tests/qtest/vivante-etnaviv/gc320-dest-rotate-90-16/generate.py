#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate bounded GC320 16-bit destination-rotation workloads."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SOURCE = RAM + 0x6000
DESTINATION = RAM + 0x4000
STRIDE = 16
WIDTH = HEIGHT = 8
RECT = (2, 1, 5, 3)
SRC_ORIGIN = (1, 2)

FORMATS = {
    "r5g6b5": (4, lambda x, y: (((3 + x + y) & 31) << 11) |
               (((11 + x * 3 + y * 5) & 63) << 5) |
               ((7 + x * 2 + y) & 31)),
    "a4r4g4b4": (1, lambda x, y: (0xf << 12) |
                 (((2 + x + y) & 15) << 8) |
                 (((4 + x * 2 + y) & 15) << 4) |
                 ((6 + x + y * 3) & 15)),
    "a1r5g5b5": (3, lambda x, y: (((x + y) & 1) << 15) |
                 (((3 + x + y) & 31) << 10) |
                 (((7 + x * 2 + y) & 31) << 5) |
                 ((11 + x + y * 3) & 31)),
}


def words(data):
    return struct.pack("<{}I".format(len(data)), *data)


for name, (format_code, color) in FORMATS.items():
    output = ROOT / name
    output.mkdir(parents=True, exist_ok=True)
    source = bytearray(STRIDE * HEIGHT)
    destination = bytearray([0xA5] * (STRIDE * HEIGHT))
    expected = bytearray(destination)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            struct.pack_into("<H", source, y * STRIDE + x * 2, color(x, y))

    left, top, right, bottom = RECT
    src_x, src_y = SRC_ORIGIN
    for y in range(top, bottom):
        for x in range(left, right):
            pixel = struct.unpack_from(
                "<H", source,
                (src_y + y - top) * STRIDE + (src_x + x - left) * 2)[0]
            dest_x = WIDTH - 1 - y
            dest_y = x
            struct.pack_into("<H", expected, dest_y * STRIDE + dest_x * 2,
                             pixel)

    state = [0] * 32
    state[0] = SOURCE
    state[1] = STRIDE
    state[3] = format_code
    state[4] = (src_y << 16) | src_x
    state[10] = DESTINATION
    state[11] = STRIDE
    state[12] = (1 << 16) | WIDTH
    state[13] = (2 << 12) | format_code
    state[23] = (1 << 20) | 0x0C
    state[25] = (HEIGHT << 16) | WIDTH

    setup = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
    if len(setup) & 1:
        setup.append(0)
    setup += [(1 << 27) | (1 << 16) | (0x12b4 // 4), HEIGHT]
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
    print(f"wrote 16-bit GC320 destination rotation fixture: {name}")
