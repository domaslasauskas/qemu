# GC320 YUY2 horizontal filter fixture

This deterministic qtest fixture drives GC320 `HOR_FILTER_BLT` with packed
YUY2 4:2:2 input (`Y0 Cb Y1 Cr`) and an A8R8G8B8 destination. It exercises
limited-range BT.601 and BT.709 conversion before the nine-tap horizontal
filter. The checked-in command streams, packed input, and complete expected
surfaces let qtests run without Etnaviv or XTS firmware at test time.

The command stream is generated in `generate.py`. The register values and
packing follow the Etnaviv Vivante 2D state description (`rnndb/state_2d.xml`,
format 7) and `doc/2d.md` in the captured Etnaviv source snapshot. The i.MX6
Reference Manual, §32.4.1.11–32.4.1.13, documents YUY2 as a filter input and
the BT.601/BT.709 conversion equations. `PE_CONTROL` bit 0 selects the color
space according to the Etnaviv state description.

The fixture checks every byte of the guarded 8x4 output for both color spaces,
FE DMA completion, EVENT5 interrupt delivery, migration of the selected color
space and filter kernel, reset behavior, and no destination effects for source
address wrap or a reserved color-space control value.

Provenance: this is a deterministic Etnaviv-format workload assembled from
the public register description and the manual conversion equations. It is not
a captured XTS7 proprietary-driver stream and makes no claim of physical GPU
pixel parity. The checked-in generator is the fixture source; run
`python3 generate.py` to regenerate the binaries.
