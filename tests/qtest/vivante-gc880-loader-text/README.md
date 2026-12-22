# Captured Starting UI glyph draw

These raw inputs exercise the centered `Starting XTS user interface:` A8
glyph draw observed in the original-firmware QEMU run recorded as Round356.
The associated trace is
`.oh-my-qemu/came-bpt-xts7/logs/round356-trace.log`; draw address `0xffec6414`
uses 204 indices, 136 vertices, a 735x152 A8 texture, and writes the
1024x600 framebuffer at `0x2c600000` with a 4096-byte stride. The draw is
followed by a 42-vertex dots draw and later color-cache flushes.

| Fixture | Capture source | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| `atlas-a8.bin` | `output/round356-draw-ffec6414-texture.raw` | 111872 | `782bb1a6e98be9261dc125d9763ba04bd05d45b6d26442f4b10b26df4ceb59e2` |
| `stream0.bin` | `output/round356-draw-ffec6414-stream0.raw` | 2176 | `645ef87e7ebf2844c59f7d2cb0ee4437123e97f62899e152b6f19323a8424db9` |
| `stream1.bin` | `output/round356-draw-ffec6414-stream1.raw` | 544 | `fae21e9f7c2109da84e92d09f3678f1ba6e08a1bb4243a51b1113828151842b7` |
| `indices-u16.bin` | `output/round358-loader-gpu/indices.raw` | 408 | `12d3875b3294fb85c44af6028b30fa4e0f5080b32a6eb32b01c8c96eafd4f012` |

The Round356 capture retained the draw's atlas and vertex streams but did not
save its index buffer. The index fixture is from the Round358 capture of the
same 204-index/136-vertex glyph-quad topology; its indices repeat the
four-vertex, two-triangle pattern. This provenance gap remains explicit.

The trace also identifies the earlier atlas producer at ``0xffec0b64``. Its
color target is ``0x2d1d67c0`` with ``PE_COLOR_FORMAT`` ``0x06010f10`` and a
2240-byte row stride; a later draw samples that address as a 4x4 tiled A8
texture. Before Round 361 the renderer treated a clear ``SUPER_TILED`` bit as
linear rows. Round 361 corrects this: normal GC880 color targets use 4x4 tiled
addressing, while the bit selects 64x64 supertiling.

The qtest replays the captured sampler, vertex and pixel shader state and
checks pixels against a CPU calculation of the tiled A8 fetch,
bilinear filtering with the i.MX6 five-bit texture-coordinate precision,
smoothstep alpha shader and captured blend equation. The five fractional
coordinate bits come from NXP i.MX6Solo/6DualLite Reference Manual Rev. 3,
Table 33-5, page 1631. The manual does not state how ``ROUND_UV`` applies that
precision; rounding to five bits is the model's fixture-calibrated
interpretation. The qtest pins five RGB samples at ``(410,261)``,
``(420,265)``, ``(480,265)``, ``(560,270)`` and ``(600,270)`` over the
synthetic solid target. Their expected values are calculated independently
from the raw A8 atlas, captured vertex streams, shader bytecode and uniforms,
then checked within one RGB code value to account for fixed-point blending;
alpha is exact. The bytecode and constants are present in
``test_came_xts7_gpu_gc880_a8_glyph_reference``. No firmware boot, Etnaviv
runtime or image capture is needed to run it.

Round356's raw framebuffer was captured after the draw trace but before the
later command-stream color-cache flush. It is not used as a post-flush pixel
oracle. A post-flush surface from the physical GPU is not available. The atlas
fixture came from a pre-fix QEMU run and is a compatibility reproduction, not
an expected image for the corrected producer. The corrected layout is checked
by the Etnaviv-derived frame695 qtest; refreshed target atlas bytes and visible
homescreen output remain unverified.
