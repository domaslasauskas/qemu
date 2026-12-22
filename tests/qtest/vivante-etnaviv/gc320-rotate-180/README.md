# SPDX-License-Identifier: GPL-2.0-or-later

# GC320 180-degree source rotation fixture

This deterministic command and pixel fixture adapts the FE/GC320 `BIT_BLT`
layout of Etnaviv's `attic/test2d/bitblt2d_rotate.c`. Etnaviv's public
`rnndb/state_2d.xml` defines `DE_ROT_MODE.ROT180=5`, the source rotation field
in `ROT_ANGLE`, and the register at 0x12bc. The example uses the dedicated
90-degree source-rotation configuration; this fixture selects `ROT_ANGLE.SRC`
encoding 5 and keeps all other angle bits zero.

The 8x8 source and destination strides hold a 3x2 rectangle. The fixture uses
distinct source pixels and nonzero source origin so the expected output checks
180-degree source-coordinate reversal rather than a no-op copy. Guard bytes
outside the destination rectangle remain 0xa5. `resume.bin` contains only the
draw, EVENT 5 and FE END tail, allowing qtest to verify migrated rotation
state.

`generate.py` regenerates command, source, destination, expected and resume
files with Python's standard library. The fixture is a deterministic Etnaviv
adaptation, not a byte-for-byte capture or silicon reference image. The
register enum is public evidence; physical GC320 pixel parity and XTS7
`galcore` stream compatibility remain unverified.

Provenance: Etnaviv snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`, `rnndb/state_2d.xml` and
`attic/test2d/bitblt2d_rotate.c`.
