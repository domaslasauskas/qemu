#!/usr/bin/env python3
"""Generate scaled two-axis GC320 horizontal/vertical filter fixtures."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SRC = RAM + 0x6000
DST = RAM + 0x4000
SRC_W, SRC_H = 20, 16
SRC_STRIDE = SRC_W * 4
DST_W = DST_H = 8
DST_STRIDE = DST_W * 4


def pack(words):
    return struct.pack("<{}I".format(len(words)), *words)


def source_pixel(x, y):
    return (0xB7000000 | ((x * 13 + y * 5) & 0xff) << 16 |
            ((x * 7 + y * 17) & 0xff) << 8 |
            ((x * 29 + y * 11) & 0xff))


def kernel_rows():
    rows = [[0, 0, 0, 0x1000, 0x2000, 0x1000, 0, 0, 0]
            for _ in range(17)]
    rows[6] = [0, 0, 0x1000, 0x1000, 0x2000, 0, 0, 0, 0]
    rows[10] = [0, 0, 0, 0, 0x5000, -0x1000, 0, 0, 0]
    return rows


def coefficient(rows, phase, tap):
    if phase > 16:
        phase = 32 - phase
        tap = 8 - tap
    return rows[phase][tap]


def make_case(axis):
    if axis == "horizontal":
        target = (1, 1, 7, 5)
        origin_x = (4 << 16) | 0x3000
        origin_y = (2 << 16) | 0x8000
        factor_x = 0x18000
        factor_y = 0x18000
        command_kind = 5
    else:
        target = (1, 1, 5, 7)
        origin_x = (3 << 16) | 0x8000
        origin_y = (4 << 16) | 0x3000
        factor_x = 0x18000
        factor_y = 0x14000
        command_kind = 6

    source = bytearray(SRC_STRIDE * SRC_H)
    for y in range(SRC_H):
        for x in range(SRC_W):
            struct.pack_into("<I", source, y * SRC_STRIDE + x * 4,
                             source_pixel(x, y))

    expected = bytearray([0xA5] * (DST_STRIDE * DST_H))
    left, top, right, bottom = target
    rows = kernel_rows()
    for y in range(top, bottom):
        sy_fixed = (origin_y + (y - top) * factor_y)
        source_y = sy_fixed >> 16
        for x in range(left, right):
            sx_fixed = origin_x + (x - left) * factor_x
            source_x = sx_fixed >> 16
            center = source_x if axis == "horizontal" else source_y
            phase = (sx_fixed >> 11) & 31 if axis == "horizontal" else \
                    (sy_fixed >> 11) & 31
            accum = [0] * 4
            for tap in range(9):
                sample_x = center + tap - 4 if axis == "horizontal" else \
                           source_x
                sample_y = source_y if axis == "horizontal" else \
                           center + tap - 4
                value = source_pixel(sample_x, sample_y)
                coeff = coefficient(rows, phase, tap)
                for channel in range(4):
                    accum[channel] += ((value >> (channel * 8)) & 0xff) * coeff
            pixel = sum(max(0, min(255, (part + 0x2000) >> 14)) <<
                        (channel * 8) for channel, part in enumerate(accum))
            struct.pack_into("<I", expected, y * DST_STRIDE + x * 4, pixel)

    state = [0] * 37
    state[0] = SRC
    state[1] = SRC_STRIDE
    state[3] = 6
    state[8] = factor_x
    state[9] = factor_y
    state[10] = DST
    state[11] = DST_STRIDE
    state[13] = (command_kind << 12) | 6
    state[23] = 0x0030CCCC
    state[25] = (DST_H << 16) | DST_W
    windows = [0, (SRC_H << 16) | SRC_W, origin_x, origin_y,
               (top << 16) | left, (bottom << 16) | right]
    words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
    words += [(1 << 27) | (len(windows) << 16) | (0x1298 // 4)] + windows
    if len(words) & 1:
        words.append(0)
    table = [value for row in rows for value in row]
    words.append((1 << 27) | (77 << 16) | (0x1800 // 4))
    for index in range(77):
        low = table[index * 2] & 0xffff if index * 2 < len(table) else 0
        high = table[index * 2 + 1] & 0xffff if index * 2 + 1 < len(table) else 0
        words.append(low | (high << 16))
    words.extend([
        (1 << 27) | (1 << 16) | (0x1294 // 4),
        0 if axis == "horizontal" else 1,
        (1 << 27) | (1 << 16) | (0x3804 // 4),
        (1 << 5) | 5,
        2 << 27,
        0,
    ])
    assert len(words) * 4 == 520
    return bytes(source), pack(words), bytes(expected)


source, _, _ = make_case("horizontal")
(ROOT / "source.bin").write_bytes(source)
for axis in ("horizontal", "vertical"):
    _, command, expected = make_case(axis)
    (ROOT / f"command-{axis}.bin").write_bytes(command)
    (ROOT / f"expected-{axis}.bin").write_bytes(expected)
print("wrote horizontal/vertical two-axis scaled filter cases")
