# GC320 two-axis scaled filter fixture

This deterministic fixture drives horizontal and vertical filter blits with
both 15.16 stretch factors non-unity and both VR source origins containing
fractional components. The horizontal operation filters across X and advances
source Y by the programmed vertical factor. The vertical operation filters
across Y and advances source X by the horizontal factor. Each output compares
the entire 8x8 destination, including 0xa5 guard bytes around the active
window. The fixture also exercises one negative filter coefficient.

Etnaviv's `rnndb/state_2d.xml` at repository snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273` defines `STRETCH_FACTOR_LOW.X` at
0x1220 and `STRETCH_FACTOR_HIGH.Y` at 0x1224 as 15.16 values, and states that
filter blits consume all 31 bits. It identifies `VR_SOURCE_ORIGIN_LOW.X` and
`VR_SOURCE_ORIGIN_HIGH.Y` at 0x12a0/0x12a4 as source-window fractional
coordinates. The same repository's `attic/test2d/filterblt2d.c` derives the
factors from source and destination dimensions. Neither source defines exact
sample rounding for these VR source-origin registers. This fixture uses
unsigned 16.16 accumulation and selects the integer source sample with the
upper 16 bits as a candidate interpretation. Exact origin representation and
rounding need a physical capture or pixel-parity check.

The fixture's command streams, source image and expected surfaces are generated
by `generate.py` using Python's standard library. The qtest consumes the
committed `.bin` files directly; no Etnaviv driver, firmware or physical GPU is
needed at test time. It checks FE DMA progress and EVENT5, resets and reloads
the complete state/kernel, migrates and resumes from the VR start command
without reprogramming factors, origins or kernel, and rejects coordinates that
map outside the declared source window before output or event completion.

This is source-derived Etnaviv protocol evidence, not a byte-for-byte target
capture. The XTS7 uses proprietary `galcore`; target stream parity and physical
pixel parity remain unverified. It does not claim complete GC320 or XTS7 support.
