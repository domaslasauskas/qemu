# GC320 YV12 vertical-filter fixture

This deterministic qtest fixture drives GC320 `VER_FILTER_BLT` with planar
YV12 4:2:0 source planes and an A8R8G8B8 destination. The source window is
8x16, luma stride is eight bytes, and U/V strides are four bytes. The command
streams exercise limited-range BT.601 and BT.709 conversion before the existing
nine-tap vertical filter. Complete guarded 8x8 output buffers are checked in.

The YV12 format ID and U/V state follow Etnaviv `rnndb/state_2d.xml`, format
15, and `doc/2d.md` from snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`. Color equations follow the i.MX6
Reference Manual §§32.4.1.11–32.4.1.13. Every vertical tap reads Y at the
source coordinate and U/V at `(source_x / 2, source_y / 2)`. The command stream
loads PE_CONTROL separately before the vertical start.

The fixture stores planes in Linux YV12 order (Y, V, U), assigning the
corresponding buffers to the named VPLANE and UPLANE registers. Etnaviv's
`filterblt2d_fromplanar.c` example assigns its second file plane to UPLANE and
third to VPLANE, opposite that order. The example does not validate this
mapping, and no physical capture confirms it; the fixture therefore tests the
register-based mapping as an explicit hypothesis, not established target
behavior.

The qtest compares all destination bytes for both color spaces, checks FE DMA
completion and EVENT5, reads migrated source format/plane pointers/color
selector before replaying the migrated kernel, checks reset retention, and
rejects a wrapping V-plane address before destination or IRQ effects.

`generate.py` regenerates the source planes, commands and expected surfaces
using Python's standard library. The fixture is source-derived and deterministic;
it is not a proprietary XTS7 capture and makes no physical pixel-parity claim.
