# GC320 YV12 horizontal filter fixture

This deterministic fixture adapts Etnaviv's
`attic/test2d/filterblt2d_fromplanar.c` FE state and horizontal VR start. It
programs YV12 4:2:0 source planes, a linear A8R8G8B8 destination, a 1.0
horizontal 15.16 factor, and stored phase-8 asymmetric coefficients in the
nine-tap 1.14 kernel. The source buffer layout follows YV12: luma, V, then U;
the GPU U and V address registers point at the matching planes.

Each source tap reads its luma and the shared 2x2-subsampled chroma sample.
The fixture exercises both BT.601 and BT.709 limited-range clamping and
conversion equations from the i.MX 6 reference manual before applying the
filter coefficients. `PE_CONTROL` bit 0 selects BT.601 (0) or BT.709 (1), as
specified by Etnaviv's register description. Plane rows have distinct chroma
values and include out-of-range Y/U/V values to exercise clamping. The qtest
compares the complete guarded 8x4 destination under both color spaces, then
verifies FE completion and EVENT 5 IRQ acknowledgement. It migrates and reuses the filter table,
checks reset retention, and rejects a wrapping V-plane address and unsupported
PE_CONTROL bits before changing the destination or raising EVENT 5.

`generate.py` regenerates the BT.601 and BT.709 command/expected-surface pairs
plus `y-plane.bin`, `v-plane.bin`, and `u-plane.bin` with Python's standard
library. The test uses these files without Etnaviv, DRM, firmware, physical
hardware, or runtime expectation generation.

Protocol provenance: Etnaviv repository snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`, `attic/test2d/filterblt2d_fromplanar.c`
and `rnndb/state_2d.xml`. Plane order is confirmed by
`linux-imx/Documentation/DocBook/media/v4l/pixfmt-yuv420.xml`, which specifies
Y, then Cr/V, then Cb/U for YV12. Etnaviv's example assigns the second file
plane to UPLANE and the third to VPLANE, opposite to that YV12 order. This
fixture follows the named UPLANE/VPLANE registers and Linux format order; the
example does not validate that mapping, and no physical capture confirms it.
Pixel conversion provenance: i.MX 6Solo/DualLite Reference Manual Rev. 3,
§32.4.1.11–32.4.1.13, which lists YV12 as a filter input and specifies BT.601
and BT.709 clamp/conversion equations. Etnaviv's register definitions
identify PE_CONTROL bit 0 as the BT.601/BT.709 selector. The fixture is a
source-derived protocol test, not a physical XTS7 capture. The target's vendor
`galcore` path did not provide an Etnaviv submit capture.
