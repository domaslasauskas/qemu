# SPDX-License-Identifier: GPL-2.0-or-later

# GC320 alpha-blit fixture

This deterministic fixture adapts the register and ``DRAW_2D`` layout from
Etnaviv's ``attic/test2d/bitblt2d_alpha.c``. It selects a deliberately narrow
PE2.0 case: linear A8R8G8B8 source and destination, no color key, no global
alpha, source premultiplication, no destination premultiplication or
demultiplication, and Porter-Duff source-over factors (ONE and inverse source
alpha). The source rectangle begins at (0, 0), and a clipped 6x6 destination
rectangle starts at (1, 1) in the 8x8 destination.

The expected RGB output is ``(src * src_alpha + dst * (255 - src_alpha) +
127) / 255``; output alpha is ``src_alpha + (dst_alpha * (255 - src_alpha) +
127) / 255``. This is the fixture's integer rounding rule. NXP's reference
manual gives the Porter-Duff SRC_OVER factors but does not state channel
rounding or prove this proprietary ``galcore`` submission shape. The qtest
validates full output and guard pixels, FE DMA and EVENT 5, interrupt
acknowledgement, rejection without output for unsupported blend state and an
inaccessible source range, migration of blend registers, and reset of register
state with framebuffer retention.

``generate.py`` uses only Python's standard library to regenerate the command,
source, initial destination, and expected destination. Qtest consumes these
files directly and needs no Etnaviv driver or GPU at runtime.

Provenance: Etnaviv Project ``etna_viv/attic/test2d/bitblt2d_alpha.c`` and
``etna_viv/rnndb/state_2d.xml`` from snapshot
``b8c8a578b61cee36425a876db8ce17aefeaa1273`` (inspected locally under
``/private/tmp/round323-etna_viv``). The stream is an adaptation for stable
QEMU tests, not a byte-for-byte physical capture. The XTS7 uses vendor
``galcore``; no Etnaviv-compatible submission path was available on the target.
