# GC880 R5G6B5 texture fetch fixture

This fixture submits a deterministic, 1x1 `R5G6B5` texture through the GC880
pixel `TEX` path. The one texel is `0xa6b3`; it expands independently to the
opaque output word `0xffa5d79c`. The allocation is 128 bytes because HALIGN=16
pads the width to 16 texels and the base tile stores 4x4 texels. The qtests
exercise nearest and bilinear sampling, compare five guest target pixels to
`expected-rgba.bin`, check both target guards, verify FE END and EVENT 5, and
check that an unsupported format produces no target writes.

`generate.py` uses only Python's standard library. The qtest needs no Etnaviv
runtime, DRM device, firmware, or hardware capture.

Provenance: Etnaviv source snapshot `b8c8a578b61cee36425a876db8ce17aefeaa1273`.
`rnndb/common_3d.xml` defines texture format `R5G6B5` as code 11, and
`attic/driver/etna_translate.h` maps `PIPE_FORMAT_B5G6R5_UNORM` to that format.
The qtest reuses the already captured XTS7 triangle geometry/vertex shader to
exercise the GC880 FE draw path; only the texture payload and expected pixel
fixture are generated here. This establishes emulator behavior, not XTS7
`galcore` use of RGB565 textures.
