# GC320 packed vertical-filter fixture

This deterministic qtest fixture drives GC320 `VER_FILTER_BLT` with packed
YUY2 (`Y0 Cb Y1 Cr`) and UYVY (`Cb Y0 Cr Y1`) 4:2:2 rows and an A8R8G8B8
destination. Four checked-in command streams cover both layouts with limited-
range BT.601 and BT.709 conversion before the nine-tap vertical filter. The
full expected 8x8 destination includes untouched guard bytes.

The command format IDs and FE/state ordering follow Etnaviv's `state_2d.xml`
formats 7 and 8 and `doc/2d.md` from snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`. The conversion equations follow
the i.MX6 Reference Manual §§32.4.1.11–32.4.1.13. `PE_CONTROL` is loaded by a
separate FE `LOAD_STATE` before the vertical start. The qtest checks guest
pixels, FE DMA completion, EVENT5 IRQ/acknowledgement, reset retention,
migration readback and replay of source format, selector and kernel state,
and pre-effect rejects for
source address wrap and misalignment.

`generate.py` regenerates the source, command streams, and expected pixels
using Python's standard library. The corpus is source-derived and deterministic;
it is not an XTS7 proprietary-driver capture and makes no physical pixel-parity
claim.
