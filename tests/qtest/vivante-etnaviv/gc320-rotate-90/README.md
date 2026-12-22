# SPDX-License-Identifier: GPL-2.0-or-later

# GC320 dedicated 90-degree source rotation fixture

This deterministic command/pixel fixture adapts the FE/GC320 `BIT_BLT`
workload in Etnaviv's `attic/test2d/bitblt2d_rotate.c`. Etnaviv's
`rnndb/state_2d.xml` describes the source rotation width/enable register at
0x1208 and the source rotation height register at 0x12b8. Its sample submits
the dedicated rotation configuration with square geometry and does not provide
an expected image or specify clockwise versus counterclockwise output.

The fixture places a 3x2 source subrectangle at nonzero source origin (1,1)
inside an 8x8 backing surface and writes a 2x3 destination rectangle inside an
8x8 guarded surface. The expected pixels exercise the clockwise mapping chosen
by this QEMU subset. `resume.bin` contains only the draw, EVENT 5 and FE END
tail for migration replay.

`generate.py` regenerates command, source, destination, expected and resume
files with Python's standard library. The fixture is a deterministic Etnaviv
adaptation, not a byte-for-byte capture or silicon reference. Physical pixel
orientation and XTS7 `galcore` stream compatibility remain unverified.

Provenance: Etnaviv snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`, `rnndb/state_2d.xml` and
`attic/test2d/bitblt2d_rotate.c`.
