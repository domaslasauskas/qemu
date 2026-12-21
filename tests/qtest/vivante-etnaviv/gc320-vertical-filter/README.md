# GC320 vertical filter fixture

This deterministic fixture adapts Etnaviv's
`attic/test2d/filterblt2d_fromplanar.c` pass ordering and the
`rnndb/state_2d.xml` GC320 register definitions. It programs a linear A8R8G8B8
source and destination, VR source and destination windows, a 1.0 vertical step
in 15.16 format, and the 17 stored rows of nine signed 1.14 filter
coefficients. The successful pass uses phase 8 and an asymmetric vertical
two-tap kernel; other stored phases use an identity center tap. Phase 24 is
rejected because available sources do not establish its mirrored tap anchoring.

The 520-byte stream contains FE `LOAD_STATE` packets, the VR vertical start,
EVENT 5, and END. It samples an 8x16 source into a guarded 8x8 output window.
The qtest compares the entire destination, then checks FE completion and event
IRQ acknowledgement. It migrates the coefficient table and replays without
rewriting it, narrows the source window so the final vertical taps exceed it,
and rejects phase 24, an out-of-window tap span, and a non-unity horizontal
factor (which this vertical-only slice does not implement). Each reject occurs
before destination changes or EVENT 5.

`generate.py` regenerates `command.bin`, `source.bin`, and `expected.bin` with
Python's standard library. The test uses these files directly, without
Etnaviv, DRM, physical hardware, firmware, or runtime-generated expectations.

Provenance: Etnaviv repository snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`, inspected locally under
`/private/tmp/round323-etna_viv`; relevant files are
`attic/test2d/filterblt2d_fromplanar.c` and `rnndb/state_2d.xml`. The fixture is
adapted for deterministic qtest input and is not a physical XTS7 capture. The
XTS7 uses the vendor `galcore` path; no compatible Etnaviv submit path was
available on the target.
