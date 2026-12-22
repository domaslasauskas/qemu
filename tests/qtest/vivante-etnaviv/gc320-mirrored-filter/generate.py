#!/usr/bin/env python3
"""Generate deterministic GC320 mirrored-polyphase horizontal/vertical tests."""

from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent
RAM = 0x10000000
SRC = RAM + 0x6000
DST = RAM + 0x4000
DEST_W = DEST_H = 8
DEST_STRIDE = DEST_W * 4
TARGET = (1, 1, 7, 7)
PHASES = (17, 24, 31)


def pack(words):
    return struct.pack("<{}I".format(len(words)), *words)


def pixel(x, y):
    return (0xB7000000 | ((y * 0x001d0311) & 0x00ff0000) |
            ((x * 0x00000513) & 0x0000ff00) | ((x * 19 + y * 31) & 0xff))


def kernel_rows():
    rows = []
    for phase in range(17):
        coeffs = [0] * 9
        coeffs[4] = 0x4000
        rows.append(coeffs)
    rows[1] = [0, 0, 0, 0x1000, 0, 0, 0x3000, 0, 0]
    rows[8] = [0, 0, 0, 0, 0x1000, 0x3000, 0, 0, 0]
    rows[15] = [0, 0, 0x5000, 0, 0, -0x1000, 0, 0, 0]
    return rows


def make_case(axis, phase):
    if axis == "horizontal":
        src_w, src_h = 16, 8
        origin_x, origin_y = (4 << 16) | (phase << 11), 0
        src_stride = src_w * 4
        command = 5
    else:
        src_w, src_h = 8, 16
        origin_x, origin_y = 0, (4 << 16) | (phase << 11)
        src_stride = src_w * 4
        command = 6

    source = bytearray(src_stride * src_h)
    for y in range(src_h):
        for x in range(src_w):
            struct.pack_into("<I", source, y * src_stride + x * 4, pixel(x, y))

    rows = kernel_rows()
    mirrored = 32 - phase
    coeffs = list(reversed(rows[mirrored]))
    expected = bytearray([0xA5] * (DEST_STRIDE * DEST_H))
    left, top, right, bottom = TARGET
    for y in range(top, bottom):
        for x in range(left, right):
            out_x, out_y = x - left, y - top
            center = 4 + (out_x if axis == "horizontal" else out_y)
            accum = [0] * 4
            for tap, coefficient in enumerate(coeffs):
                sx = center + tap - 4 if axis == "horizontal" else out_x
                sy = out_y if axis == "horizontal" else center + tap - 4
                value = pixel(sx, sy)
                signed = coefficient if coefficient < 0x8000 else coefficient - 0x10000
                for channel in range(4):
                    accum[channel] += ((value >> (channel * 8)) & 0xff) * signed
            value = sum(max(0, min(255, (part + 0x2000) >> 14)) <<
                        (channel * 8) for channel, part in enumerate(accum))
            struct.pack_into("<I", expected, y * DEST_STRIDE + x * 4, value)

    state = [0] * 37
    state[0] = SRC
    state[1] = src_stride
    state[3] = 6
    state[8] = 0x10000 if axis == "vertical" else 0x10000
    state[9] = 0x10000 if axis == "vertical" else 0
    state[10] = DST
    state[11] = DEST_STRIDE
    state[13] = (command << 12) | 6
    state[23] = 0x0030CCCC
    state[25] = (DEST_H << 16) | DEST_W
    source_rect = ((6 if axis == "horizontal" else src_h) << 16) | src_w
    target_rect = (bottom << 16) | right
    windows = [0, source_rect, origin_x, origin_y,
               (top << 16) | left, target_rect]
    words = [(1 << 27) | (len(state) << 16) | (0x1200 // 4)] + state
    words += [(1 << 27) | (len(windows) << 16) | (0x1298 // 4)] + windows
    if len(words) & 1:
        words.append(0)
    table = [coefficient for row in rows for coefficient in row]
    words.append((1 << 27) | (77 << 16) | (0x1800 // 4))
    for index in range(77):
        low = (table[index * 2] if index * 2 < len(table) else 0) & 0xffff
        high = (table[index * 2 + 1] if index * 2 + 1 < len(table) else 0) & 0xffff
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
    return source, pack(words), bytes(expected)


for axis in ("horizontal", "vertical"):
    source, _, _ = make_case(axis, 17)
    (ROOT / f"source-{axis}.bin").write_bytes(source)
    for phase in PHASES:
        _, command, expected = make_case(axis, phase)
        (ROOT / f"command-{axis}-phase{phase}.bin").write_bytes(command)
        (ROOT / f"expected-{axis}-phase{phase}.bin").write_bytes(expected)

print("wrote six mirrored-phase commands and guarded expected surfaces")
