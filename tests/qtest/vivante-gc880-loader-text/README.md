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
by the Etnaviv-derived frame695 qtest.

## Starting UI replay and physical label comparison

The focused Starting UI qtest also replays a later capture from the diagnostic
QEMU workload. It uses the original vertex streams, atlas, shader state and
the 204-vertex text draw at ``0xffeba29c``. The texture is 1168x109 A8 with
4x4 tiling (HALIGN 16), size word ``0x006d0490``. The draw writes the
1024x600 supertiled color target at ``0x2c600000``. It is followed in the
capture by the normal color-cache flush and a captured ``0x20000686`` resolve
with source stride ``0x80004000``. The qtest checks the drawn label against a
physical device framebuffer capture and checks that resolve linearizes the
supertiled pixels while swapping red and blue. It also checks guards around
the resolve destination.

| Fixture | Capture source | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| ``starting-ui-atlas-a8.bin`` | QEMU Round363 texture at ``0xffeba29c`` | 130816 | ``51f3b6eab62653de0c0e8ee689a0cf9ec7203ab19ffef2aa775007c992dd1f5b`` |
| ``starting-ui-stream0.bin`` | QEMU Round363 vertex stream 0 | 2176 | ``f211c393914dc993126460e552be16aad374d5c1c6aee388ad072d49999ddf2b`` |
| ``starting-ui-stream1.bin`` | QEMU Round363 vertex stream 1 | 544 | ``19dc2a3c08c14c2ec86b9527225bad09a720cad4731bfaacc4c9146374306864`` |
| ``indices-u16.bin`` | Round358 glyph index buffer | 408 | ``12d3875b3294fb85c44af6028b30fa4e0f5080b32a6eb32b01c8c96eafd4f012`` |
| ``starting-ui-before-label-rgbx.bin`` | Unit 111 fb0 sample 100, crop ``[368,259,288,21]`` | 24192 | ``a178eae65369a80b93945235f8b9f704afca05390f7ff61d8ae9a80ddc6c5585`` |
| ``starting-ui-after-label-rgbx.bin`` | Unit 111 fb0 sample 101, same crop | 24192 | ``7ca7133fdf459af2ea58756ab14c3ed2fba48e0c70c25947c325167dc989ead9`` |

The physical reference is from
``XTS7.local/emulator-state/111-vivante-live-20261123T203404Z/roi-startUI``.
Samples 100 and 101 were captured about 200 ms apart at 20:35:43 UTC; the
label and animated dots changed in that interval. Both samples describe a
4096-byte fb0 line length and the ROI ``[332,220,360,160]``. The qtest compares
the 288x21 label crop after the draw with sample 101, with a mean RGB error
limit of four codes and a per-channel maximum of 20. The recorded replay had
mean error 2.9289 and maximum 20. This is a localized display-memory
comparison, not proof that the full screenshot or Qt home screen matches.

The Round363 atlas and streams are captured from QEMU's proprietary XTS
workload; they are not Etnaviv-generated fixtures. The Etnaviv reference is
used for the tiled layout and resolve channel-swap behavior. The historical
Round313 screenshot shows rendered output with horizontal bands, not the atlas
memory itself. Its appearance is consistent with the earlier linear-row
interpretation of tiled texture data. The current focused replay verifies the
captured text draw and resolve path; other glyph draws, UI text, texture
formats, screen scanout, and overall XTS7 visual parity remain open.

Round364 also replays the same label shader with sampler index 1. Sampler 0 is
configured to read a transparent decoy buffer, while sampler 1 points to the
captured atlas. The physical framebuffer crop and resolve assertions remain
unchanged, so passing proves that the shader fetches the selected sampler
slot. Etnaviv's sampler-state builder indexes independent sampler views in
the texture state array; see
`Mesa etnaviv_texture_state.c <https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/master/src/gallium/drivers/etnaviv/etnaviv_texture_state.c>`_.
The workload and atlas are proprietary XTS captures, not Etnaviv-generated
inputs. Vertex-shader texture sampling and more than two simultaneous slots
remain untested.
