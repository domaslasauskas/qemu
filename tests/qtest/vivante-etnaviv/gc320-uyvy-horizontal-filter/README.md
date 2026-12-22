# GC320 UYVY horizontal filter fixture

This deterministic qtest fixture drives GC320 `HOR_FILTER_BLT` with packed
UYVY 4:2:2 input (`Cb Y0 Cr Y1`) and an A8R8G8B8 destination. Adjacent pixels
share Cb/Cr. It exercises limited-range BT.601 and BT.709 conversion before
the nine-tap horizontal filter. The checked-in command streams, packed input,
and full expected surfaces run in qtests without Etnaviv or XTS firmware.

The command stream is generated in `generate.py`. The format number and byte
layout follow the Etnaviv Vivante 2D state description (`rnndb/state_2d.xml`,
format 8) and `doc/2d.md` in the captured Etnaviv source snapshot. The i.MX6
Reference Manual, §32.4.1.11–32.4.1.13, documents UYVY as a filter input and
the BT.601/BT.709 conversion equations. `PE_CONTROL` bit 0 selects the color
space according to the Etnaviv state description.

The fixture checks every byte of both guarded 8x4 output surfaces, FE DMA
completion, EVENT5 interrupt delivery, migration with BT.709 and the filter
kernel retained, reset behavior, and no destination effects for source-address
wrap or a reserved color-control value.

Provenance: this is a deterministic Etnaviv-format workload assembled from
the public register description and manual conversion equations. It is not a
captured XTS7 proprietary-driver stream and makes no claim of physical GPU
pixel parity. Run `python3 generate.py` to regenerate the binaries.
