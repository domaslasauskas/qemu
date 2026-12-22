# GC320 16-bit color-key fixtures

These deterministic source/destination key workloads adapt the Etnaviv FE and
GC320 state layout from `attic/test2d/bitblt2d.c`. The Etnaviv `state_2d.xml`
describes source and destination color keys in their respective surface
formats. The public sample disables key transparency, so these enabled
R5G6B5, A4R4G4B4 and A1R5G5B5 comparisons are QEMU model fixtures, not captured
silicon output or XTS7 `galcore` streams.

Each fixture has a 16-byte stride, 8x3 source and destination surfaces, an
inclusive source and destination key range, and a clipped one-row test region.
Expected data exercises source-key endpoints, destination-key endpoints, a
source-transparent pixel, a destination miss, and successful copies. `resume.bin`
contains the draw/event tail used after migration to verify key-state reuse.
Regenerate all binaries with `./generate.py`.
