# GC320 90-degree destination rotation fixture

This deterministic fixture adapts Etnaviv's `attic/test2d/bitblt2d_rotate.c`
and `rnndb/state_2d.xml` from snapshot `b8c8a578b61cee36425a876db8ce17aefeaa1273`.
The Etnaviv source identifies `DEST_ROTATION_CONFIG` at 0x1230 as a 90-degree
destination-surface control with a 16-bit width and enable bit 16. The backing
surface height is at `DEST_ROTATION_HEIGHT`, 0x12b4. The example initializes
these registers but disables destination rotation; it does not supply an
expected rotated image or establish direction.

The generated command uses one linear A8R8G8B8 `BIT_BLT`, an 8x8 source and
backing destination, and a 3x2 logical source rectangle. The QEMU test contract
maps that rectangle clockwise to a guarded transposed 2x3 destination region.
Clockwise orientation is a candidate model behavior, not a silicon result.
The fixture checks every backing pixel, including guards. It is not a captured
XTS7 `galcore` stream. Regenerate with `python3 generate.py`.
