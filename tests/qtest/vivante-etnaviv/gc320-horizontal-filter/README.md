# GC320 horizontal filter fixture

This deterministic fixture adapts Etnaviv's `attic/test2d/filterblt2d.c`
state setup and the `rnndb/state_2d.xml` filter-kernel description. It programs
linear A8R8G8B8 source and destination surfaces, the VR source and destination
windows, a 1.0 horizontal step in 15.16 format, and the 17 stored rows of nine
signed 1.14 filter coefficients. The successful pass uses phase 8 and an
asymmetric two-tap kernel; the other stored phases use an identity center tap.
Phase 24 is tested as an unsupported mirrored phase because available sources
do not establish its exact tap anchoring.

The 520-byte stream contains FE `LOAD_STATE` packets, the VR horizontal start,
EVENT 5, and END. The fixture samples a 16x2 source into a guarded 8x4 output
window. The qtest compares the whole destination, including untouched guards,
then checks FE completion and event IRQ acknowledgement. It also migrates the
coefficient table and replays without rewriting it, narrows the advertised
source window so the final filter taps exceed it, and rejects phase 24. Both
rejections stop before changing destination memory or raising EVENT 5.

`generate.py` regenerates `command.bin`, `source.bin`, and `expected.bin` with
Python's standard library. The test uses these files directly, without Etnaviv,
DRM, physical hardware, firmware, or runtime-generated expectations.

Provenance: Etnaviv repository snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`, inspected locally under
`/private/tmp/round323-etna_viv`; relevant files are
`attic/test2d/filterblt2d.c` and `rnndb/state_2d.xml`. The fixture is adapted
for deterministic qtest input and is not a physical XTS7 capture. The XTS7
uses the vendor `galcore` path; no compatible Etnaviv submit path was available
on the target.
