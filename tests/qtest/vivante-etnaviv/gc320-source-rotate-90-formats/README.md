# SPDX-License-Identifier: GPL-2.0-or-later

# GC320 dedicated 90-degree source rotation formats

These deterministic fixtures adapt Etnaviv's `attic/test2d/bitblt2d_rotate.c`
and the source-rotation fields in `rnndb/state_2d.xml`, from snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`. The Etnaviv sample enables source
rotation and programs dimensions, but it uses square geometry and provides no
expected pixels or rotation direction.

Each format uses a non-square 3x2 source rectangle at a nonzero origin and
writes a 2x3 destination rectangle at a nonzero origin inside guarded 8x8
surfaces. Expected bytes exercise the clockwise mapping chosen by this QEMU
subset. Resume files contain the draw, EVENT 5 and FE END tail for migration
replay. `generate.py` regenerates all binaries using Python's standard
library.

These fixtures are Etnaviv-derived adaptations, not XTS7 `galcore` captures
or a silicon output reference. Pixel orientation and the extension to
X8R8G8B8/RGB16 remain unverified against physical GC320. AC5 stays open.
