# GC320 stretch-blit fixture

This deterministic fixture adapts the command and register setup in Etnaviv's
`attic/test2d/stretchblt2d.c`. The reference example writes the source/dest
addresses and strides, source origin and size, 15.16 stretch factors, format,
ROP, clip, and a `DRAW_2D` rectangle. Its source pixels and rectangle origins
are randomized. This fixture keeps the same FE/GC320 state layout and factor
formula, substitutes a reproducible 16x16 source, and uses an exact integer
factor of three so expected sample coordinates do not depend on fractional
rounding behavior.

The Etnaviv register description is `rnndb/state_2d.xml`: `STRETCH_FACTOR_LOW`
at 0x1220, `STRETCH_FACTOR_HIGH` at 0x1224, and
`DEST_CONFIG.COMMAND=STRETCH_BLT` (4). It describes the factors as 15.16 and
states that stretch blit consumes the integer part. The fixture therefore
checks a 3x source step (16x16 to 6x6), with fractional factors, filter blits,
rotation, tiling, blending, color keys, and formats other than A8R8G8B8 outside
its supported contract.

The 168-byte command stream contains a 32-word `LOAD_STATE`, one `DRAW_2D`
rectangle, EVENT 5, and END. Addresses are fixed for the qtest RAM map:
command 0x10001000, destination 0x10004000, and source 0x10006000. The source
surface is 16x16 with a 64-byte stride. The 8x8 destination uses a 32-byte
stride, starts with 0xa5 guard bytes, and receives six source samples in each
dimension at coordinates 0, 3, 6, 9, 12, and 15.

`generate.py` regenerates `command.bin`, `source.bin`, and `expected.bin` with
Python's standard library. The qtest consumes the committed binaries directly;
it does not require Etnaviv, DRM, a physical GPU, or XTS firmware at runtime.

Provenance: Etnaviv project, `etna_viv/attic/test2d/stretchblt2d.c` and
`etna_viv/rnndb/state_2d.xml`, repository snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273` (source inspected locally under
`/private/tmp/round323-etna_viv`). The sample is adapted for deterministic
QEMU tests, not claimed as a byte-for-byte physical command capture. The
available i.MX6Solo XTS7 board uses the vendor `galcore` driver, and no active
Etnaviv-compatible submission path was available there.
