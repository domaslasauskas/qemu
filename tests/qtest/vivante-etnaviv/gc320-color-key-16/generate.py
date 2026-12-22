#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate bounded GC320 16-bit source/destination key fixtures."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SOURCE = RAM + 0x6000
DESTINATION = RAM + 0x4000
STRIDE = 16
WIDTH = 8
HEIGHT = 3
CLIP = (1, 0, 7, 3)

FORMATS = {
    "r5g6b5": (4, 0x1000, 0x2000),
    "a4r4g4b4": (1, 0x4000, 0x5000),
    "a1r5g5b5": (3, 0x8000, 0x9000),
}


def pack_words(values):
    return struct.pack("<{}I".format(len(values)), *values)


for name, (fmt, source_key, dest_key) in FORMATS.items():
    output = ROOT / name
    output.mkdir(parents=True, exist_ok=True)
    source = bytearray(STRIDE * HEIGHT)
    destination = bytearray([0xA5] * (STRIDE * HEIGHT))
    src_low, src_high = source_key, source_key + 2
    dst_low, dst_high = dest_key, dest_key + 2

    for y in range(HEIGHT):
        for x in range(WIDTH):
            value = (source_key + 10 + y * WIDTH + x) & 0xffff
            struct.pack_into("<H", source, y * STRIDE + x * 2, value)

    # Rows outside the active test row and x=0/7 are unchanged guard pixels.
    cases = {
        1: (src_low, dst_low),       # source-key low: transparent
        2: (src_high, dst_high),     # source-key high: transparent
        3: (src_low - 1, dst_low - 1),  # destination miss: preserve
        4: (src_high + 1, dst_low + 1), # both tests allow the copy
        5: (src_low - 1, dst_low),   # destination low is inclusive
        6: (src_high + 1, dst_high), # destination high is inclusive
    }
    for x, (src_pixel, dst_pixel) in cases.items():
        struct.pack_into("<H", source, 1 * STRIDE + (x - 1) * 2, src_pixel)
        struct.pack_into("<H", destination, 1 * STRIDE + x * 2, dst_pixel)
    expected = bytearray(destination)
    for x, (src_pixel, dst_pixel) in cases.items():
        if src_pixel < src_low or src_pixel > src_high:
            if dst_low <= dst_pixel <= dst_high:
                struct.pack_into("<H", expected, 1 * STRIDE + x * 2,
                                 src_pixel)

    state = [0] * 32
    state[0] = SOURCE
    state[1] = STRIDE
    state[3] = fmt
    state[6] = src_low
    state[10] = DESTINATION
    state[11] = STRIDE
    state[13] = (2 << 12) | fmt
    state[23] = (1 << 20) | 0x0c
    state[24] = CLIP[1] << 16 | CLIP[0]
    state[25] = CLIP[3] << 16 | CLIP[2]

    setup = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
    if len(setup) & 1:
        setup.append(0)
    tail = [
        (1 << 27) | (3 << 16) | (0x12d4 // 4), (2 << 8) | 2, 0, src_high,
        (1 << 27) | (1 << 16) | (0x12c4 // 4), dst_low,
        (1 << 27) | (1 << 16) | (0x12e0 // 4), dst_high,
        (4 << 27) | (1 << 8), 0,
        (CLIP[1] << 16) | CLIP[0], (CLIP[3] << 16) | CLIP[2],
        (1 << 27) | (1 << 16) | (0x3804 // 4), (1 << 5) | 5,
        2 << 27, 0,
    ]
    words = setup + tail
    for filename, payload in (
            ("command.bin", pack_words(words)),
            ("resume.bin", pack_words(tail)),
            ("source.bin", source),
            ("destination.bin", destination),
            ("expected.bin", expected)):
        (output / filename).write_bytes(payload)
    print(f"wrote 16-bit GC320 color-key fixture: {name}")
