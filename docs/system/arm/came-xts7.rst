Came BPT XTS 7 WIFI (``came-xts7``)
===================================

Overview
--------

The ``came-xts7`` machine models the Came BPT XTS 7 WIFI board around the
existing ``TYPE_FSL_IMX6`` model for the shared i.MX6Solo/DualLite SoC IP. It
adds board-specific storage, RTC, Wi-Fi
SDIO, SGTL5000 codec-control, and ST1633I touch-controller connections; it
does not define a second i.MX6 SoC. The physical target has one Cortex-A9 CPU
and 512 MiB of RAM at ``0x10000000``. The shared SoC retains the captured
Linux-visible i.MX6DL family identity with ``DIGPROG=0x00610003``.

Supported devices
-----------------

The machine reuses the devices instantiated by ``TYPE_FSL_IMX6`` in
``hw/arm/fsl-imx6.c``. These include the Cortex-A9 CPUs, GIC, UARTs, I2C,
USDHC, FEC, GPIO, timers, SPI, and USB controllers.

The i.MX6 reference manual defines AIPSTZ1/2 access-control registers, but the
Unit111 live device tree contains only ``reg`` properties for those nodes,
without ``compatible`` or ``status``. Linux exposes no AIPSTZ resource in
``/proc/iomem``, and the captured i.MX6 boot does not call the BSP's AIPSTZ
configuration helper. A read-only ``/dev/mem`` probe faults before returning
register values. The board retains unimplemented windows there; full master
privilege/access-firewall behavior remains unsupported for bare-metal guests.

The shared ANATOP model retains the captured ``DIGPROG=0x00610003`` family
identity. Its USB PLL3 and PLL7 control words at ``0x020c8010`` and
``0x020c8020`` implement the documented writable fields and reset value
``0x00012000``. Their active-high POWER bit projects LOCK immediately while
powered, matching the captured Linux driver's lock poll. This stores control
and status state only; it does not generate PLL clocks or model lock time.

The target's captured device tree disables all four USB controller nodes.
Read-only inspection of the physical unit finds the USBMISC platform driver
bound and both USB PHY devices present, but no USB controller platform device
or USB interrupt. The USBNC register block at ``0x02184800`` is not modeled;
the captured USB children therefore do not run the Linux per-controller
USBMISC register callbacks. The shared USB core and PHY devices remain available.
Enabling USB in a guest still requires the USBNC register subset and board
connector, role, and power behavior.

The CAAM at ``0x02100000`` remains an unimplemented SoC peripheral. The target
has its ``caam`` controller driver and both ``caam_jr`` job-ring drivers bound;
``/proc/crypto`` lists CAAM-backed algorithms, and the accumulated IRQ count
shows two interrupts on job ring 0 and none on ring 1 in the captured sample.
The driver bindings and registered algorithms do not establish that any
cryptographic descriptor completed successfully; the IRQ counters are
cumulative and do not identify a descriptor or its result. In QEMU's captured
Linux boot, reads through the
placeholder return an all-zero CAAM ID and both job rings fail their reset
flush, so the Linux drivers do not initialize a usable job ring. The i.MX6
secure-memory address ``0x00100000`` is currently a read-only ROM region; this
does not model CAAM access control or secure-memory commands. A CAAM model needs
the versioned global and job-ring register contract, DMA descriptor and result
semantics, error reporting, interrupt behavior, and secure-memory behavior
before CAAM algorithms can be presented as functional. No cryptographic job
execution is modeled.

The machine-specific connections are:

* Vivante GPU: the supplied DTB's GC880 3D and GC320 2D windows are mapped at
  ``0x00130000`` and ``0x00134000`` with their captured IRQ lines. The model
  implements the vendor driver's probe identity, reset-ready/idle polls, and
  retained initialization-register writes so the GPU-enabled kernel can boot
  to the userspace marker. Read-only target debugfs reports GC880 revision
  ``0x5106`` and GC320 revision ``0x5007``. GC320 accepts bounded FE command
  streams with LOAD_STATE, NOP, END, WAIT, and LINK, plus X8R8G8B8, R5G6B5,
  A8R8G8B8, A4R4G4B4, and A1R5G5B5 CLEAR rectangles and bounded
  matching-format X8R8G8B8, R5G6B5, A8R8G8B8, packed 16-bit RGB codes 0--3,
  YUY2 and UYVY source-copy BIT_BLT rectangles into guest RAM, plus integer-step
  A8R8G8B8 STRETCH_BLT downscaling. CLEAR converts
  the documented BGRA word into the named packed RGB fields; X4R4G4B4 and
  X1R5G5B5 clear remain unsupported because their unused-bit output is not
  established. For 32-bit X8R8G8B8/A8R8G8B8 CLEAR, the PE1.0 low/high words
  form a repeating eight-byte pattern. Distinct-word fills are limited to even
  rectangle x origins where left clipping preserves pattern alignment; odd or
  phase-shifted origins are rejected because the pattern phase is not established.
  Partial byte masks remain unsupported:
  the i.MX6 reference manual and PE1.0 state description disagree on the mask
  width, and no target command trace resolves the conflict. The GC320
  WAIT/LINK subset recognizes the captured driver's WAIT(200) followed by a
  two-word LINK back to the WAIT address, leaves the DMA pointer parked, and
  reports the driver's idle mask until a replacement LINK resumes the queue.
  Linked segments use bounded prefetch and direct physical command fetch. A
  qtest verifies a replacement LINK to a CLEAR command changes guest pixels,
  reset clears a parked queue, malformed WAIT bits are rejected, and migration
  preserves and resumes the queue. WAIT timing is not modeled. The core clock
  outputs follow the captured 528 MHz operating rate and stop with their CCM
  gates; selector/divider programming is not modeled. Both pixel operations
  require linear surfaces; BIT_BLT uses
  disjoint source/destination ranges and the PE1.0 source-copy ROP. The GC880 FE
  accepts a bounded initialization stream
  containing one-word LOAD_STATE packets for the MTLB configuration, MMU safe
  address, and FE-to-PE semaphore token, followed by the matching FE-to-PE
  STALL and END. The captured firmware queue additionally loads state index
  ``0x594`` with value ``1``; its semaphore state is ``0x701`` while the
  separate STALL selector is ``0x705``. A qtest runs this captured LINK/state/
  STALL/END sequence, verifies its completion pointer, and verifies reset. The
  state index is accepted only with that captured value. This bounded packet
  support does not model the 3D pipeline or prove a target draw. A valid END
  advances the FE DMA pointer; unsupported packet state or opcodes do not
  report completion. Once a nonzero MTLB base is loaded, GC880 FE command
  fetches use the vendor's 4 KiB or 64 KiB MTLB/STLB format. MTLB bit 2 selects
  the 64 KiB layout; both modes require present entries and use their encoded
  page offsets. Unmapped entries fail the fetch without advancing completion.
  The MMU qtest maps the remaining helper words and END packets through both
  table formats in guest RAM; target Linux submission is not established. This
  GC880 also accepts the captured driver startup LOAD_STATE subset for MMU and
  cache flushes, pipe selection, vertex/varying setup, and ``GL_API_MODE``
  (OpenGL value zero). It accepts the captured all-zero context batches at
  word indices ``0x180`` (16 words), ``0x191`` (4 words) and ``0x1a0``
  (16 words), plus the captured ``AUTO_FLUSH``/primitive-restart fields at
  ``0x19c``/``0x19d``, the adjacent ``0x19e`` zero/``0xffffffff`` pair, and
  64 zero generic-attribute words at ``0x1b0``, followed by sixteen captured
  generic-attribute scale values of ``0x3f800000`` (1.0). These state
  loads are followed by the captured VS decode-select value at ``0x218``. The
  FE then accepts the vendor driver's 12-word zero initialization batch for
  the first vertex-shader state range at ``0x201``. These captured state writes
  do not implement vertex shader execution. It also accepts the captured
  fixed-point LOAD_STATE of two zero primitive-assembly words at ``0x280``;
  subsequent zero primitive-assembly batches and the captured setup/raster
  values through ``0xe24``, followed by the captured zero pixel-shader setup
  at ``0x1004`` and ``0x1030``. These writes do not execute a pixel shader.
  Other fixed-point LOAD_STATE packets remain
  unsupported. The state
  addresses and meanings follow the vendor driver and Etnaviv's GC state map;
  accepted values are
  restricted to those in the captured stream. The model also handles the FE's
  64-bit packet padding. The FE qtest verifies
  the startup block advances through the context batches to an event, completes
  the command buffer, and raises the expected IRQ. These state writes enable
  command-stream progress only; they do not implement shader execution or
  establish that MegatronUI rendered. Round 291 adds the target-traced
  two-word vertex-control pair ``0x6a0=8``/``0x6a4=8`` to the bounded FE path,
  retaining the older captured ``(16,4)`` and ``(12,4)`` pairs. Its
  ``gpu-frame695-stride8-render`` qtest places this pair before the indexed
  draw, verifies both stream fetches at stride 8, checks the resulting 3,919
  changed color pixels and stable surface hash, and checks depth/resolve
  effects, decoys, guards, FE completion and EVENT IRQ/ack. A later original
  firmware replay reaches a linked wait with 83 queue submissions, 8 FE
  completions and 108 instanced draw bounds, but does not reproduce the exact
  ``(8,8)`` packet in that capture. At that stage the QMP screen still showed
  a black main panel. Round 292 fixes the captured GC880 Z transform described
  below. Larger shader, texture, later-draw and scanout behavior remain
  unsupported. Round 270 adds the exact
  captured global state write ``0x381c=4`` to the bounded FE state path. The
  captured HAL initializes this word to zero but gives it no symbolic meaning;
  the model treats the value as opaque. A qtest checks FE advancement, state
  readback, EVENT IRQ and reset, and confirms other values and the neighboring
  word remain unsupported. This does not implement shader execution or claim
  rendered output. Round 308 accepts the exact captured ``VS_INPUT[0]`` word
  ``0x03010200``. The existing bounded vertex-fetch path uses its first three
  bytes for the active inputs in a three-input indexed draw; a route-compatible
  frame695-derived qtest submits the route with the draw, checks the resulting
  guest surface and guard memory, resolves the surface, and verifies FE
  completion and EVENT IRQ/ack. The accepted word is capture-specific; other
  routing encodings and general vertex shader behavior remain unsupported.
  This qtest does not
  establish a visible Qt home screen or physical pixel parity.
  Round 309 extends this bounded draw path to the captured interleaved GC880
  vertex input layout: the four element words, route ``0x03010200`` and stream
  strides ``0x14``/``0x4``. The qtest packs the frame695-derived position,
  texture-coordinate and scalar streams into a 20-byte guest vertex record,
  submits the first captured indexed draw and checks the guest surface against
  a no-draw baseline, guard memory, FE completion and EVENT IRQ/ack. Trace evidence
  distinguishes the completed draw from the baseline. It rejects a valid
  element declaration whose byte span exceeds the 20-byte stream before raster
  work and checks stream-state reset and migration.
  The qtest isolates this draw from the later context restore and draw in the
  capture; those later operations remain outside this slice.
  A headless replay of the current original firmware reaches unsupported GC880
  state ``0xa80=0x388570af``. That run does not submit the captured
  ``0x14``/``0x4`` pair and does not establish a visible Qt home screen.
  This proves the modeled input fetch path can consume that layout; it does not
  reproduce the captured application's vertex data or establish a visible Qt
  home screen, physical pixel parity, or general GC880 vertex support.
  Round 309's original-firmware trace captured the ``PA`` state word
  ``0x0a80=0x388570af`` as the stop after its earlier draw sequence. Round 310
  exercises that previously captured word in the frame695-derived indexed draw,
  through resolve, EVENT completion and reset. The Etnaviv map labels
  ``0x0a80`` ``PA_VIEWPORT_UNK00A80``; QEMU retains the captured word as opaque
  state and assigns it no viewport or raster meaning. This test demonstrates
  command progress and guest surface writes with the state present, not
  physical-GPU pixel parity.
  Round 311 follows the original-firmware stop at ``VS.INPUT_COUNT`` offset
  ``0x0808`` with the captured four-input value ``0x204``. The Etnaviv map
  defines the low count as four and leaves bits 12:8 unknown; QEMU preserves
  the captured high field without assigning it extra semantics. A frame695-
  derived indexed draw test combines the four captured elements and route
  ``0x03010200`` with the 20/4 two-stream layout, then checks guest surface and
  resolve writes plus FE/EVENT completion. This is bounded input-fetch and
  draw-path evidence, not general four-input GPU support or display scanout.
  The qtest also checks reset and migration of the captured setup words.
  The original-firmware replay passed ``0x0808=0x204`` and executed 304
  indexed draws before stopping at ``0x085c=0x00390000``. Its deswizzled guest
  target shows the UI background, status bar and navigation; center text remains
  visibly garbled. This is target-memory evidence from headless QEMU, not host
  scanout or physical pixel parity.
  Round 312 executes the captured GC880 vertex-shader range written to
  ``0x085c``. The Etnaviv map identifies this as the inclusive instruction
  range; the target writes ``0x00390000`` for instructions 0 through 57.
  QEMU bounds the range to the 1024-instruction store and runs it through the
  existing vertex interpreter. A frame695-derived qtest submits this range
  with captured shader state and verifies surface writes, resolve, FE/EVENT
  completion, reset and migration. In the original-firmware replay, the
  diagnostic does not write ``0x00390000``: it records 163 draw-instanced and
  draw-bounds pairs using shorter captured vertex ranges, with no FE draw
  rejects and 1,008 raster rejects. Serial confirms ``MegatronUI`` running as
  guest PID 488 after 60 seconds. Deswizzled target memory shows the UI
  background, status/navigation and garbled center text. This remains guest
  memory evidence, not host scanout or physical pixel parity, and the Qt home
  screen is not verified. Other shader programs and general GC880 behavior
  remain unsupported.
  Round 322 uses the GC880 Rev. 5106 shared 512-instruction shader store
  documented in NXP's *i.MX Graphics User's Guide*, Rev. 11.1, Section 5.6,
  Table 27, page 62 (``https://www.nxp.com/docs/en/user-guide/UG10159.pdf``).
  The bounded interpreter
  now rejects shader ranges whose inclusive end exceeds instruction 511. A
  frame695-derived qtest runs the captured pixel-shader range 504--511 after
  the lower vertex-shader range and verifies the expected guest color writes,
  FE/EVENT completion and reset. A companion qtest submits a range starting at
  512 and verifies that the FE stops without advancing its completion pointer
  or raising the EVENT IRQ. Other instruction encodings and full GC880 shader
  behavior remain unsupported.
  The firmware trace records writes to vertex uniform words ``0x5068`` and
  ``0x506c`` before later GPU state that the current model does not yet
  support. A frame695-derived qtest submits those writes before a captured
  textured indexed draw and checks guest-memory surface effects and FE/EVENT
  completion in both runs. It varies only shader-used vertex uniform word
  ``0x5000`` and compares the surfaces; the changed output proves the
  bounded interpreter consumes scalar vertex uniform state. The trace and
  qtest do not establish that the target shader reads ``0x5068`` or ``0x506c``.
  General shader and Qt home-screen support remain unsupported.
  Round 315 keeps a 32-line, 64-byte-per-line GC880 texture cache across draws
  and invalidates it when FE ``LOAD_STATE`` writes the texture-cache bit
  (``0x4``) to ``0x380c``. Its frame695-derived qtest uses an A8 8x8 tiled
  texture, changes guest backing memory, confirms the old texels remain visible
  until a captured ``0x380c=0x7`` flush, then confirms the new texels are used.
  It also checks unaligned-texture fallback, reset and migration invalidation,
  guest-surface changes, FE completion and EVENT status. This implements the
  evidenced 2 KiB texture-cache capacity and one flush target; it does not claim
  the GC880 replacement policy, other cache targets, general texture behavior
  or complete GPU support.
  Round 316 adds 16-line, 64-byte color and Z write-back caches for the
  renderer's non-tile-status surfaces. FE ``LOAD_STATE 0x380c`` bit 1 writes
  dirty color lines to guest RAM; bit 0 writes dirty Z lines; bit 2 continues
  to invalidate texture lines. The frame695-derived qtest checks cache
  eviction, separate color and Z flush effects, reset invalidation, FE/EVENT
  completion and IRQ, and migration of dirty lines followed by a destination
  flush. Cache replacement is deterministic in QEMU but not asserted to match
  silicon. CPU writes do not snoop resident fragment lines, and the compressed
  tile-status fast-clear path bypasses these fragment caches. The manual's
  GPU3D feature table lists both 16 Z lines and a contradictory 32-line Z
  entry; the dedicated Z/stencil table also says 16. This model uses 16 Z
  lines. Full cache coherence, tile-status cache interaction, physical pixel
  parity and complete GPU support remain open.
  The state names above match the captured Etnaviv register map; the test
  evidence is the original-firmware trace and guest-memory qtest, not the
  mutable upstream map.
  GC880 and GC320 also accept the driver's one-word FE EVENT LOAD_STATE packet
  at state index ``0xE01`` for command-destination events. Both cores also
  accept the pixel-destination EVENT used by the captured driver to signal
  command queue events. QEMU returns zero for CHIP_MINOR_FEATURES1 bit 3, so this
  captured driver appends five zero LOAD_STATE words at index ``0x0100``;
  both cores accept only that exact count and zero payload. The event ID sets a
  bit in ``AQIntrAcknowledge`` at offset ``0x10``; ``AQIntrEnbl`` at ``0x14`` masks
  the level-high core IRQ, and reading the acknowledge register clears pending
  bits. The board routes GC880 and GC320 IRQs to GIC SPIs 9 and 10. Other
  interrupt causes remain unsupported. Focused qtests cover command and pixel
  destinations on both cores, the captured padded stream, malformed GC880
  padding, masking, clear-on-read, reset, and migration with a pending
  interrupt. EVENT handling is synchronous; it does not emulate pixel-engine
  latency or prove that preceding rendering work occurred. The GC880 MMU
  translates FE command fetches and the supported draw, texture, surface and
  resolve accesses. A bounded indexed-triangle shader/raster path writes guest
  surfaces and the Round316 non-tile-status color/Z caches publish dirty lines
  on the captured flush bits. Other 3D commands, automatically generated
  completion/error IRQ causes, complete shader coverage, tile-status cache
  coherence and full 3D acceleration remain unsupported. Bounded IPU
  channel-23 scanout provides a host-visible
  framebuffer surface. The supplied-DTB marker boot is a
  kernel boot regression; it
  does not establish that Linux submitted this GC880 stream.

* USDHC1: removable SD card, supplied with ``-drive if=sd,index=0``.
* USDHC2: partial CSR UniFi SDIO discovery, function-1 page selectors and
  memory-window accesses, and generic card-interrupt delivery. Its common CIS
  reports the target's observed vendor/product ID ``032a:0007``. CCCR
  ``IENx``/``INTx``, the function-1 pending bit, active-low DAT1, SDHCI
  ``CARD_INT`` status, and the existing USDHC2-to-GIC SPI 23 route are
  connected. The function-1 data apertures are fixed 4 KiB windows at
  ``0x4000`` (program memory) and ``0x8000`` (shared DMEM). The captured
  driver's 16 KiB logical ranges use four selected 4 KiB pages in each window;
  qtests cover selectors ``0x3800`` through ``0x3803`` and ``0`` through ``3``. Physical
  selector limits and memory extents remain unknown. The card's QOM property
  ``pending-functions`` is an emulator-side event stimulus; it does not
  represent a firmware-generated interrupt cause.
* USDHC3: eMMC, supplied with ``-drive if=sd,index=2``. EXT_CSD byte 228
  advertises ``0x07`` for alternate, DDR and high-speed boot capability, as
  read from the target. The target currently selects no boot partition. Its
  reported 2 MiB boot areas and 512 KiB RPMB use QEMU's packed eMMC image
  layout. The board qtest switches between the default user area and both boot
  areas and verifies that reads come from each configured extent. The shared
  SDHCI/uSDHC path supports successful Auto CMD23 for finite CMD18 and CMD25
  transfers. On i.MX uSDHC, the model maps MIX_CTRL bit 7 to the standard
  Auto CMD23 transfer-mode state and preserves ARGUMENT2 writes made before
  that mode is enabled, matching the captured Linux driver. Auto CMD23 error
  status reporting and DDR signal timing are not modeled. Read-only Unit111
  inspection confirms 4096 sectors per boot area; sysfs marks both block
  devices read-only and their first sectors are zero-filled. Linux reports
  ``unknown partition table`` without an I/O error. The post-Auto-CMD23
  diagnostic boot reports the same. Earlier
  boot-area I/O errors coincided with card-wide MMC timeouts and are absent
  from the corrected boot; its ``ro``/``noload`` root still does not verify
  Linux filesystem writes. A separate captured Linux boot with ``rw`` and
  QEMU ``snapshot=on`` completed ext4 journal recovery and mounted in ordered
  data mode. Its SD trace records 82 CMD25 writes in the diagnostic p2 extent;
  each follows a nonzero CMD23 block count, with no MMC/I/O or lost-page-write
  errors. The backing image hash stayed unchanged. This verifies guest-side
  writes in a disposable snapshot, not durable writes to the physical target.
* SNVS low-power RTC at ``0x020cc034``: reuses the shared i.MX SNVS child.
  Came initializes the 47-bit 32768-Hz counter at zero with LPCR ``DP_EN``
  set; Linux enables ``SRTC_ENV`` during probe. The modeled subset includes
  the counter, driver initialization word, alarm status, one-shot alarm timer
  and consumer IRQ (GIC SPI 19 / Linux IRQ 51). The live target reports this
  as rtc1 and the separate PCF8563 as rtc0. Silicon reset values are unknown.
* I2C2 address ``0x51``: PCF8563 clock/calendar and the documented alarm
  comparator, AF flag, countdown timer, timer-expiry flag and active-low INT
  output. The existing device also models CLKOUT_control and exposes the
  selected 32768, 1024, 32 or 1 Hz rate through a QEMU clock output. While
  STOP is set, the model keeps 32768 Hz available and reports 0 Hz for divided
  rates, inferred from the stopped divider chain. The
  generic countdown supports the four documented source rates and level or
  pulse timer interrupts; remaining countdown and pulse deadlines survive
  migration. The board does not connect INT or CLKOUT because the captured
  device tree contains no PCF8563 interrupt or clock route.
* I2C2 address ``0x52``: writable 128-byte 24C01-compatible EEPROM seeded
  from the captured board image. With no backing drive, writes remain in
  memory across a guest reset but are not persisted across QEMU process
  restarts. The configured 16-byte write page wraps its address counter within
  the page. After STOP immediately following a data-byte ACK, both read and
  write addressing NACK for the configured 5 ms write-cycle profile. A
  same-device repeated START keeps the transaction open; STOP after a new read
  address does not start a cycle. Changing address selects the new device
  without signaling STOP to the previous one. This uses the ST M24C01
  compatible-family maximum; the fitted vendor remains unidentified. The
  optional ``eeprom-drive`` machine property connects a QEMU block backend;
  its first 128 bytes then supply and retain the EEPROM image.
  QEMU migration carries the EEPROM image, address cursor and remaining
  virtual busy interval. Source and destination must use matching EEPROM size,
  page size, write-cycle profile, writable mode and backing-drive presence; any
  optional backend must use consistent contents and storage semantics.
* I2C2 address ``0x0a``: SGTL5000 read-only chip ID and a register-accurate
  control subset for ``CHIP_DIG_POWER``, ``CHIP_SSS_CTRL``,
  ``CHIP_LINREG_CTRL``, ``CHIP_CLK_CTRL``, ``CHIP_I2S_CTRL``,
  ``CHIP_PLL_CTRL``, ``CHIP_CLK_TOP_CTRL``, ``CHIP_LINE_OUT_CTRL``,
  ``CHIP_LINE_OUT_VOL``, ``CHIP_ADCDAC_CTRL``, DAC volume, analog
  ADC/headphone controls, analog routing/zero-cross control and microphone
  gain. The target-visible ``DAP_CTRL``, ``DAP_PEQ``, bass-enhance,
  ``DAP_AUDIO_EQ``, surround, EQ-band and channel-volume words also use
  documented reset values and read-only masks from SGTL5000 Rev. 7, including
  ``CHIP_REF_CTRL`` VAG/bias/small-pop fields and AVC threshold and attack/decay
  rate register state. The conflicting
  ``DAP_AVC_CTRL`` at ``0x0124`` resets to ``0x5100`` with RO mask
  ``0x8cde`` from Table 56; captured Linux writes ``0x0510`` and regmap debugfs
  shows that cache value. QEMU applies the documented RO bits; AVC processing,
  line-output signal and audio samples are not modeled. These registers expose
  state only: the target's DAP enable bit is clear, and no DSP effects, analog
  gain/routing, clocks, conversion and I2S audio data flow remain unmodeled.
  Captured ALSA controls and the regmap view do not prove analog output.
* I2C2 address ``0x21``: ADV7280 main User-map control subset, reset and
  power-down controls, with captured GPIO3 pin 19 power-down, GPIO4 pin 11
  reset, GPIO1 pin 4 INTRQ and GPIO4 pin 15 VST wiring. User STATUS1 lock
  status and the lock/unlock subset of the Interrupt/VDP map drive the
  documented mask, clear, polarity and duration behavior on INTRQ. Host
  ``input-locked`` stimulus supplies digital lock transitions for testing;
  it does not model analog detection. The raw ``intrq-level-high`` test
  property overrides the derived output. VST remains a raw GPIO stimulus.
  Read-only Unit111 surveys on 2026-12-03 and 2026-12-11 find the Linux
  ``adv7180`` I2C driver bound and ``/dev/video0`` registered as ``Mxc Camera``.
  A fresh read-only V4L2 query on 2026-12-12 reports a 288x352 YU12 capture
  format and current crop 720x625, equal to the driver's reported default and
  bounds. The raw Round142 target log also reports 720x625; its summary
  mistakenly says 720x576. The earlier Round75 raw log reports 720x576. These
  software crop snapshots differ, but neither establishes an analog input
  mode or active frame stream. Earlier V4L2 inspection reported ``CSI IC MEM``
  as input 0 and zero read buffers; a separate survey found no process using
  ``/dev/video0`` and no ``/dev/media0`` graph. The
  captured Linux driver defines ``CSI IC MEM`` as its default input-table label;
  the label and registered node do not prove an active input or stream. The
  two fresh ``/proc/interrupts`` samples two seconds apart show no change in
  ADV7280 GPIO IRQs or IPU SPIs 37/38; cumulative counts do not establish camera
  frames or identify an IPU interrupt source.
  ADV7280 decode, BT.656, and the IPU capture path remain unsupported.
  A read-only Unit111 fbdev inventory on 2026-12-12 reports mode 1024x600,
  virtual size 1024x1200, 32 bits per pixel and 4096-byte stride. These values
  agree with the previously sampled IPU channel-23 1024x600 geometry and stride.
  The hash of the first 64 framebuffer bytes was unchanged across two seconds;
  this small software-visible sample does not establish the physical buffer
  address, current page, IPU fetch, page flips or visible scanout.
  The current fbdev virtual geometry does not identify the physical framebuffer
  start address; the read-only fixed-screen-information utility is unavailable
  on the target.
  I2C is unavailable during the approximately 2 ms
  software reset and while RESET_N is asserted. Tests honor ADI's recommended
  5 ms wait before register access after reset; that recommendation is not
  modeled as an additional hardware NACK interval. Selector values 00, 01,
  and 10 are documented; 11 is unspecified and fails closed as emulator
  policy.
* I2C3 address ``0x55``: ST1633I probe registers, one injectable protocol-A
  contact with the captured four-byte stride, active-low GPIO1 pin 7 interrupt
  and active-low GPIO4 pin 14 reset. The captured target reports
  ``MAX_NUM_TOUCHES=1``; the ST1633i silicon itself supports up to five contacts,
  but this model follows the target's one-contact configuration. Reset takes
  effect after GPIO4_14 is held low for 1 us; a shorter pulse is ignored. The
  focused qtest covers pulse qualification and reset of the report/register
  state. Migration preserves the active contact, report coordinates and
  pending GPIO interrupt.
  The captured kernel registers the SITRONIX input device. QEMU absolute
  pointer X/Y events are scaled from ``0..32767`` to the panel's
  ``0..1023``/``0..599`` range; the left button reports contact down/up.
  Each press, move while held, and release creates one protocol-A sample and
  a falling active-low IRQ. Reading the full five-byte block at ``0x11``
  acknowledges that sample and deasserts the IRQ, allowing the captured
  falling-edge driver to receive the next move. The focused
  ``came-xts7/st1633i-host-input`` qtest checks QMP-to-I2C/GPIO press, move and
  release behavior and coordinate scaling. An original-kernel diagnostic boot
  captures ``event0`` and verifies Linux multitouch tracking, two distinct
  ABS_MT_POSITION_X/Y points, and BTN_TOUCH release. The Linux input layer
  reports protocol-B events for the controller's protocol-A I2C sample.
  Touch sensing cadence and scan timing are not modeled.
* GPIO5 pins 23 and 24: red and blue LEDs using QEMU's generic ``led`` device.
* GPIO1 pins 6 and 3: active-low floor-call and alarm key inputs, controlled
  by the ``floorcall-pressed`` and ``alarminput-pressed`` machine properties.

The shared SoC also instantiates a separate partial i.MX6 GPC v1 model at
``0x020dc000``. It models IRQ mask registers IMR1–4 and the captured GPU/VPU
power request and GPU PGC control/timing registers. GPC_CNTR uses the
Solo/DualLite manual reset value ``0x00100000``; bit 20 reads as one, bit 21
stores the GPCIRQM interrupt/event-mask field, and request bits 1:0 self-clear.
The mask is stored but not routed to interrupts in this model. GPU PGC control
bit 0 enables the bit-0 power-down request. When enabled, the GPC records GPU
PGC status bit 0 and gates new GC880 and GC320 front-end submissions; bit-1
power-up reopens submissions, while the status remains set until written as
one. Submissions made while gated do not fetch commands, update DMA/event
state, or assert completion IRQs. After power-up, guest software can resubmit
and the existing supported command subset progresses. Reset starts with the
GPU domain available, and migration preserves the domain state. This is a
synchronous QEMU policy: it does not model PGC timing, analog rails, bus
isolation, VPU behavior, wake IRQ routing, or coupling to core-clock and
software-reset controls. QEMU's existing GPCv2 model is for i.MX7 and i.MX6UL
and is not used for this i.MX6Solo target.

The shared SoC has a partial MMDC0 register model at ``0x021b0000``. It starts
MDMISC and MAPSR from the captured boot DCD values and completes the Linux
MAPSR automatic-power-saving status poll with a synchronous emulator policy.
This does not implement DDR timing, refresh, self-refresh or physical power
behavior. MMDC1 and MMDC0 registers outside that subset remain unimplemented.

The shared SoC also maps a partial i.MX6 IOMUXC GPR child at ``0x020e0000``.
It stores GPR0 and GPR1 with the Rev.3 reset values and writable/read-only/
reserved masks, including the GPR1 MIPI IPU1/IPU2 gasket-versus-IOMUX
selectors at bits 19 and 20, the documented GPR2 LDB control fields, GPR3 LVDS
source selectors, and the SD4_DAT1 mux selector at ``0x344``. GPR0/GPR1 selector,
interrupt, PCIe and EIM fields are storage only; they do not route clocks or
DMA, generate interrupts or alter memory decode. The live target reads GPR0 as
``0x00000000`` and GPR1 as ``0x48441005``; the latter differs from its manual
reset value by setting TEST_POWERDOWN and GINT (bits 18 and 12); SYS_INT
(bit 14) is clear. It reads GPR2 as
``0x00000221``, GPR3 as ``0x01e00000``, and selects SD4_DAT1 ALT2 for PWM3.
The shared PWM3 output is routed to a logical SD4_DAT1 enabled/value pair only
while ALT2 is selected. The same child models the SD4_DAT1 pad-control register
at ``0x72c`` with reset ``0x1b0b0``; the captured and live value is
``0x1b0b1``. This stores documented field state but does not model analog pad
effects. SD4_DATA1 and GPIO2_IO09 endpoints, LVDS serializer/link operation
and physical backlight output remain unsupported. IPU framebuffer scanout is
described above; it does not model LVDS signaling or backlight behavior.
For the active AUDMUX4 ``audmux-4`` pin group, it also stores the DISP0_DATA20
through DISP0_DATA23 mux, pad-control and AUD4 input-daisy registers at offsets
``0xe4``–``0xf0``, ``0x3f8``–``0x404`` and ``0x798``–``0x7ac``. The captured
DT selects ALT3 and live read-only target values match the captured pinctrl
profile. This register storage does not electrically route the pads or model
AUDMUX/SSI signal flow or audio samples. Many other IOMUXC pad groups remain
unimplemented.
For the enabled I2C controller using the captured ``i2c3grp-4`` pin group,
the shared IOMUXC child also stores GPIO05, EIM_DATA18 and GPIO00 mux/pad words
and the I2C3 SCL/SDA input-daisy selectors. Captured Linux pinctrl decodes its
``0x40000000`` SION config marker into mux bit 4 and removes the marker from
the pad-control value; the decoded values match the read-only target sample.
These are register values only and do not provide electrical I2C signaling or
touch data transport.
For the active I2C controller at ``0x021a4000``, the shared IOMUXC child stores
the captured KEY_COL3/KEY_ROW3 I2C2 mux, pad-control and SCL/SDA selector words.
Linux's SION marker is decoded into mux bit 4, and the one-bit selectors match
the captured and live target profile. This remains register storage; the pins
are not electrically routed by this model.
For the enabled I2C controller at ``0x021a0000``, the shared IOMUXC child also
stores the captured EIM_D21/EIM_D28 I2C1 mux, pad-control and SCL/SDA selector
words. Linux's SION marker is decoded into mux bit 4; both one-bit selectors
match the captured and live target profile. This remains register storage and
does not implement I2C signaling or the disabled MAX11801 endpoint.
For the active USDHC2 controller at ``0x02194000``, the shared IOMUXC child
stores the selected ``usdhc2grp-2`` SD2_CMD, SD2_CLK and SD2_DAT0-DAT3 mux and
pad-control words, plus the SD2_CLK input selector. The captured DTS and
read-only target values agree with the ALT0 pin function and DAISY 1 selector.
Captured Linux detects an SDIO card on this controller. This register storage
does not model electrical SDIO signaling, Wi-Fi module firmware or network
behavior.
For the active eight-bit USDHC3 controller at ``0x02198000``, the shared
IOMUXC child stores the selected ``usdhc3grp-1`` SD3_CMD, SD3_CLK and
SD3_DAT0-DAT7 mux and pad-control words, plus the SD3_CLK input selector.
Captured Linux enumerates the eMMC on this controller and mounts its root
partition. The stored pin words do not model electrical pad effects or eMMC
signaling and data transfers.
For the enabled four-bit USDHC1 controller at ``0x02190000``, the shared
IOMUXC child stores the selected ``usdhc1grp-2`` SD1_CMD, SD1_CLK and
SD1_DAT0-DAT3 mux and pad-control words, plus the SD1_CLK input selector.
Captured Linux enumerates an SD card on this controller, while the current
read-only target sample has no mmc0 card inserted. The stored words do not
model SD pad effects or card signaling and transfers.
The active ST1633I interrupt and reset pin groups also store the GPIO_7 and
KEY_COL4 mux and pad-control words. Their ALT5 and pad-control values match
the captured DTS, manual resets, and read-only target sample. This storage does
not route GPIO pads or implement electrical reset and interrupt behavior.

The FEC at ``0x02188000`` uses the shared i.MX FEC model and exposes MDIO PHY
identifier registers ``0x0007:0xc0f1``, matching the target Linux MDIO probe
at address 0. The machine configures the PHY identifier only; link negotiation,
RMII signaling and the external PHY's full register behavior are not modeled.
This identifier is shared by Microchip LAN8710A and LAN8720A devices, so it
does not establish the fitted PHY product or its full ordering code. The
available board photos do not show a readable PHY package marking.
An earlier read-only sample found the physical target's ``eth0`` down with
zero RX/TX counters, so it did not establish active Ethernet use.
The shared IOMUXC child stores the selected ``enetgrp-4`` FEC mux and pad
words for eleven active pins and five input-daisy selectors. A full read-only
Linux pinctrl dump lists all eleven pads in ``enetgrp-4`` under
``2188000.ethernet``; separate debugfs detail confirms GPIO_16 and
GPIO_17 ownership and their pad values. GPIO_17 intentionally selects
GPIO7_IO12 on ALT5. All 30 sampled live
IOMUXC values account for the 27 active DTS words plus three inactive ENET
selectors that remain zero. A fresh sample reports ``eth0``
down with no carrier, so the modeled words do not establish Ethernet link,
physical signaling, or packet transfer.

The enabled ADV7280 node at I2C2 address ``0x21`` selects CSI0 group
``ipu1grp-6``. The shared IOMUXC child stores its eleven ALT0 mux words and
eleven pad-control words. Live pinctrl reports all eleven CSI0 pads owned by
the ADV7280 client through ``ipu1``; all mux values are zero and pad values
remain at reset ``0x1b0b0`` because the DTS group does not override pad control.
This register profile does not implement ADV7280 analog lock, CSI signaling,
frame capture, DMA or pixels.

The shared SoC maps SSI1 at ``0x02028000`` and connects its GIC SPI 46 line.
Its partial ``TYPE_IMX6_SSI`` child implements SCR, STCR, SRCR and SFCSR reset
and probe-time register semantics. STX0 stores accepted words in FIFO order and
tracks one-word or FIFO0 occupancy in SFCSR.TFCNT0. A host-injected
``tx0-shift`` event moves the oldest FIFO0 word into modeled TXSR when SSIEN
and TE are set, updating occupancy, SISR, IRQ and DMA-request levels. The
``tx0-shifted-word`` property exposes that modeled TXSR word. This stimulus
does not generate a serial clock or prove that a word reached an SSI pin or
codec. In two-channel mode, STX1 tracks FIFO1 occupancy and SFCSR exposes
TFCNT1. Clearing SSIEN resets modeled occupancy, and SISR projects
FIFO0 empty status against TFWM0 plus FIFO1 TFE1/TDE1 status. The projection
is synchronous on read; silicon updates FIFO status after the next SSI word's
first bit, which requires transfer timing not present in this subset. TLS/RLS
last-time-slot status can be injected through explicit QOM host stimuli;
SISR reads return then clear these latches, and TIE/TLSIE or RIE/RLSIE gate
their shared IRQ contribution. The model does not generate actual frame slots
or claim serial timing. The qtests assert independent TLS/RLS status and interrupt
enables, simultaneous SISR read-clear, SSI reset, and migration with pending
flags. TDE0 follows the manual's SISR reset value (set), clears on STX0 writes,
and sets when a modeled FIFO0 word moves into TXSR, even if later words remain
queued. The manual's prose says POR and SSI reset clear TDE0, which conflicts
with its SISR reset row and address map; the model follows the explicit reset
value of ``0x00003003``. FIFO1 remains
occupancy-only and TDE1 has no drain stimulus. SIER stores its
documented 25-bit value and derives the transmit interrupt from TIE, TE, the
selected FIFO0 or enabled FIFO1 service status, and its per-bit enable. The
existing GIC SPI 46 receives that level. TDMAE projects the selected status
from either active transmitter FIFO onto SSI1's legacy-named ``tx0-dma-req``
output. The captured
``dmas`` entries identify RX0 as SDMA event 37 and TX0 as event 38; the
``fsl,ssi-dma-events`` tuple is ordered TX0,RX0. The request outputs connect
to the board SDMA event inputs. For asserted events, SDMA reads the matching
CHNENBL word, latches enabled channels in the host-visible W1C EVTPEND register,
and records the request in the read-clear event mirror. This models pending
state only; scheduling and transfers are not implemented. RX0 and RX1
accept decoded words through the host-side QOM properties ``rx0-input-word`` and
``rx1-input-word``; neither is a connection to the board codec. FIFO1 input
requires SSIEN, RE and two-channel mode. FIFO1 models SRX1, RFCNT1, RDR1/RFF1/ROE1,
its single-word or 15-word capacity, W1C overrun, receive IRQ selection and its
contribution to the aggregate ``rx0-dma-req`` output. Both receive queues use
already-decoded host words; serial clocks, frame decoding, TX shifting/draining
and codec audio remain unmodeled. The target's captured ``SCR=0x105f`` selects
synchronous I2S slave mode and leaves ``TCH_EN`` clear; ``STCR/SRCR=0x28d``
select external bit clock and frame sync. ``SYNC_TX_FS`` is set, so TE is
latched on an external frame-sync edge. The measured CCM SSI1 root rate does
not establish incoming pin-edge timing, so the model does not generate
periodic frame or last-slot events. FIFO1 paths are conditional, manual-backed
shared SSI behavior; target snapshots show no FIFO1 activity.
The SSI request outputs reach SDMA event inputs 38 (TX0) and 37 (RX0). The
captured CHNENBL words select channels 1 and 2 respectively. The SDMA model
latches those enabled channels in EVTPEND and exposes the request through
EVT_MIRROR2. It does not schedule a channel.
The live target reports playback and capture PCM as RUNNING at 8 kHz stereo;
over timed read-only samples, ALSA hardware pointers advanced and SSI1 FIFO0
TX/RX counts varied while both FIFO1 counts stayed zero. The SSI IRQ counter
remained zero and the SDMA IRQ counter advanced during the same interval. This
shows runtime transfer activity but does not identify sample contents, prove
which SDMA interrupts came from SSI1, or establish audible/electrical output.
The SGTL5000 regmap view and ALSA controls are configuration readback, not a
captured I2S/analog sample stream.
The CCM now derives and exports the SSI1 clock root from the documented
PLL3-PFD2, PLL3-PFD3 or PLL4-audio selector, pre/post dividers and CCGR5 gate,
and the shared SoC connects that clock to SSI1. This clock input establishes
the documented root frequency only; it does not time FIFO shifts or generate
serial bit/frame signals. Invalid/reserved sources, unavailable external PLL3
bypass inputs, and all PLL4 bypass modes produce a stopped QEMU clock. PLL4
bypass stays disabled because the reference manual and captured Linux clock
graph place its post-divider on different sides of the bypass mux.
The same SoC maps a partial ``TYPE_IMX6_ASRC`` child at ``0x02034000`` and
connects GIC SPI 50. It retains the captured Linux initialization words for
ASRCTR, ASRIER, ASRPM1–5, ASRTFR1, ASR76K and ASR56K; ASRTFR1 implements the
task FIFO base field. Other ASRC offsets are visible placeholders, and reset
zero is emulator policy. The model does not perform sample-rate conversion,
move FIFO samples, issue DMA requests or assert ASRC interrupts.
The shared SoC also maps AUDMUX v2 at ``0x021d8000``. Its partial
``TYPE_IMX6_AUDMUX`` child stores the active PTCR1, PDCR1, PTCR4 and PDCR4
setup words. The captured DTS selects internal port 1 and external port 4; the
captured Linux machine driver derives ``0x9cc00800``, ``0x00006000``,
``0x00000800`` and ``0x00000000`` respectively. Fresh read-only Unit111 reads
match all four values. The existing focused qtest covers this profile and the
register masks. Unsupported offsets remain zero-read/discard-write
placeholders. Zero reset is deterministic QEMU policy because the target sample
is post-setup and does not establish these ports' silicon reset values. The
registers do not implement signal routing, SSI samples, or codec output. The
shared SoC also maps four PWMv2 channels at ``0x02080000`` through
``0x0208c000`` and connects their GIC SPIs 83–86. The partial model stores the
control and status registers, accepts a four-word sample FIFO, and exposes the
active sample through PWMSAR while FIFOAV counts pending words. For the
connected ``CLKSRC=IPG_HIGH`` input, the programmed prescaler and period drive
the virtual counter, compare and rollover status, repeat-aware sample changes,
FIFO-empty watermark status, and FE/ROV/CMP interrupt enables. Disabling PWM
preserves pending FIFO samples until the next enable. Active sample, FIFO,
repeat, counter, event-timer and internal output-level state survive migration.
The connected ``pwm-out`` signal follows the captured PWMCR.POUTC compare and
rollover rules for modes 00 and 01. The captured active backlight is connected
to PWM3 at ``0x02088000`` with a 40,000 ns period. The
manual's register rule permits four FIFO entries, while its
recommended pre-enable sequence warns that a fourth initial sample triggers
FWE; the model retains the four-entry/full-write-error rule, and that conflict
remains open. Other PWM clock sources and low-power/debug behavior, pad
electrical behavior, and rendered display/backlight remain unsupported. PWM3
reaches the logical SD4_DAT1 mux output only when IOMUXC selects ALT2; this
does not claim a physical pin voltage or visible backlight output.
The physical target reports brightness 2 of 7 through its backlight sysfs
interface; the logical PWM3/SD4_DAT1 route does not reproduce the physical
backlight or visible output.
The shared SoC maps a partial IPUv3H instance at ``0x02400000`` and connects
its captured sync/error interrupt inputs to GIC SPIs 6 and 5. The Common
Module ``IPU_CONF`` register at ``0x02600000`` stores the Solo/DualLite
reference-manual-defined writable fields and reads reserved bits as zero;
``IPU_DISP_GEN`` at ``0x026000c4`` stores the documented control bits with
reset value ``0x00400000``, reserved bits read as zero, and the ``DP_PIPE_CLR``
write bit self-clearing. Its register state does not clear or model a display
processor pipe. Offsets outside the documented subsets below are logged as
unimplemented. ``IPU_MEM_RST``
at ``0x026000dc`` retains the 23 memory-enable bits and completes the
documented START command synchronously; enable bit 2 clears the stored CPMEM
words. Other IPU memory banks are not modeled. A read-only target probe after
Linux initialization returned ``0x007fffff``. The shared IPU child stores the
DMFC write-channel, display-processor-channel, channel-definition, GENERAL1,
GENERAL2 and IC_CTRL configuration words at ``0x02660004..0x0266001c`` with
the documented reset values and reserved-bit masks. This covers the captured
Linux driver's register programming and read-modify-write setup. The DMFC
configuration words do not execute FIFO allocation, arbitration, IDMAC
requests or transfers; the DMFC read-channel register and status/alternate
registers remain unimplemented. VMState v23 carries these words, and streams
from earlier versions initialize them to their documented reset values.
The Round242 UI diagnostic reported a timeout waiting for a flip interrupt.
Round243 later observed channel-23 EOF status, but INT_CTRL_1[23] was disabled
in the UI probe; the absence of a timeout in that run does not prove the flip
handler was enabled or serviced. The current QEMU diagnostic also logs an
``ipu_task_thread`` NULL-pointer Oops after DMFC normal-mode setup; a current
read-only target ``dmesg`` probe did not contain a matching Oops or DMFC line.
The cause and this difference remain unresolved.
The shared IPU child also stores the 15 documented interrupt-enable words
``IPU_INT_CTRL_1..15`` at physical ``0x0260003c..0x02600074``. They reset
to zero, read reserved fields as zero and preserve writable enable bits across
migration (VMState v25). This models control-register storage and selected
channel-23 frame-event enables; other IPU event producers/routing remain
unsupported. The separate ``IPU_INT_STAT`` words are modeled as zero-reset W1C
status storage, with channel-23 EOF and NFACK producers described below. The
target's observed IPU error interrupt count does not identify which source
asserted it. CTRL9 bits 28:26 are modeled as stored enable bits,
following the captured Linux driver's initialization and the target's live
readback of ``0xdc000001``. The manual also says writing one clears each bit;
the target probe did not test that write behavior, so this wording remains an
unverified nuance documented in the Round164 register contract.
The shared IPU child stores CSI1 compander control and selected constants at
IPU-relative offsets ``0x238028..0x238064`` (physical ``0x02638028`` through
``0x02638064``). This follows the captured Linux driver's IPUv3H ``0x200000``
base fixup plus CSI1's ``0x38000`` register base and the manual's CSI1 offset.
Constant words expose the two documented 9-bit fields; the control word is
reserved and reads zero. These registers reset to zero and migrate in VMState
v24. The register contract is qtest-covered. Round160 and Round162 QEMU
diagnostic logs report writes at offset ``0x380028`` without the driver's base
fixup; this address mismatch is unresolved, and neither run accesses these
CSI1 words at ``0x238028``. They are not claimed as active target behavior.
This does not implement companding, camera capture, sensor input, CSI timing,
IDMAC, or camera DMA; those remain unsupported.
The shared IPU child stores the
documented DC map configuration words
``IPU_DC_MAP_CONF_0..26`` at IPU-relative offsets ``0x258108..0x258170``.
Pointer words filter reserved bits 31 and 15; mapping-data words filter
reserved bits 31:29 and 15:13. The captured Linux read-modify-write setup and
read-only target samples are covered by qtests. The model does not execute the
mapping tables or produce display data. Words outside this register subset,
including other DC event words, remain unimplemented and trace-visible. The
four ``IPU_DC_DISP_CONF1`` words at ``0x026580d8`` through ``0x026580e4``
store their documented low-byte fields and read reserved bits as zero. Each
resets to ``0x00000042``, matching read-only target samples; the captured
synchronous LDB path does not write these words. This model does not implement
display access-mode validation or DC transaction behavior. The
``IPU_DC_DISP_CONF2_0`` register at ``0x026580e8`` stores the documented
29-bit stride-line field, resets to zero and reads reserved bits as zero. The
captured framebuffer driver writes the configured horizontal resolution here;
the target reads ``0x00000400`` with fb0 at 1024x600. This is configuration
storage only and does not schedule DC events or display pixels. Other
``DC_DISP_CONF2`` instances remain unimplemented. The
two target-observed user general event register-0 words for events 0 and 1,
``IPU_DC_UGDE0_0`` at
``0x02658174`` and ``IPU_DC_UGDE1_0`` at ``0x02658184``, store their
documented control fields with reserved bits read as zero. The live target
reads ``0x7`` from each register. UGDE counters, event timing, priority
arbitration and DC microcode execution are not modeled.
The DI0 base clock-generator words at ``0x02640004`` and ``0x02640008``
store their documented clock-offset/period and falling/rising-edge fields;
reserved bits read as zero. The target reads ``0x10`` and ``0x10000`` from
these words. This is register storage only: the model does not derive a pixel
clock output or generate a display waveform from these values.
``DI0_GENERAL`` at ``0x02640000`` stores its documented control fields, resets
to ``0x00200000`` and reads the reserved bit 16 as zero. A captured target
sample reads ``0x00300000``. These settings are not connected to clock muxes,
sync signals, pins or display timing.
``DI0_POL`` at ``0x02640164`` stores its documented polarity-control fields,
resets to zero and reads bits 31:27 as zero. A prior read-only target sample
reads ``0x10``; the captured Linux driver updates this register using
read-modify-write operations. Stored polarity bits do not drive output pins,
and the following ``DI0_AW0`` word remains an unimplemented placeholder.
``DI0_SYNC_AS_GEN`` at ``0x02640054`` stores its documented sync-start,
VSYNC-select and sync-start-enable fields, resets to zero, and reads reserved
bits as zero. The target reads ``0x00004002``; the captured Linux framebuffer
path calls the sync-panel setup, which writes this value from its configured
mode. This register storage does not generate synchronization signals or
display timing. ``DI0_DW_GEN_0`` at ``0x02640058`` stores the documented
access/component sizes and waveform selectors with reset zero; the target
reads ``0x00000300``. ``DI0_SW_GEN0_1`` and ``DI0_SW_GEN1_1`` at
``0x0264000c`` and ``0x02640030`` store the documented first sync-wave
generator fields with reserved bits masked; the target reads
``0x2bb90000`` and ``0x10000000``. Stored selectors and counters do not
execute waveforms or configure physical pins. ``DI0_SW_GEN0_2`` at
``0x02640010`` and ``DI0_SW_GEN1_2`` at ``0x02640034`` now store the
documented generator-2 fields with reserved bits masked; the live target reads
``0x2bb90001`` and ``0x31601000``. This extends register configuration
storage only. Captured Linux writes ``DI0_SW_GEN0_3..9`` and
``DI0_SW_GEN1_3..9`` at ``0x02640014..0x0264002c`` and
``0x02640038..0x02640050``; these fourteen words store their documented
generator fields with reserved bits masked. Diagnostic guest writes include
the 1024x600 mode values, but this is not live target readback. None of the
stored generators execute or produce display waveforms. ``DI0_DW_GEN_1`` at
``0x0264005c`` stores its documented
access/component size and waveform selector fields, resets to zero, and
reads back the live target value zero. The captured Linux helper supports
this register index, though the synchronous display setup configures waveform
generator 0. Both registers are configuration storage only; waveform
execution, pin timing and pixels remain unsupported.
``DI0_DW_SET3_0`` at ``0x02640118`` stores the documented rising- and
falling-edge positions in bits 8:0 and 24:16, with reserved bits reading zero
and reset value zero. The live target reads ``0x00020000``; the captured
Linux display setup writes ``(down << 16) | up`` to waveform set 3. This is
configuration storage only: it does not execute the waveform or drive panel
signals. Other data-wave set registers remain unimplemented.
``DI0_STP_REP_1`` at ``0x02640148`` stores both documented 12-bit repeat
fields, with reserved bits masked; the target sample reads zero. The captured
driver reads and updates the selected half while configuring sync generators.
``DI0_STP_REP_2`` and ``DI0_STP_REP_3`` at ``0x0264014c`` and
``0x02640150`` store their documented packed fields with the same mask. The
target reads ``0x02580000`` and ``0x00000400``, matching the captured
progressive 1024x600 mode's 600-line and 1024-pixel repeat counts. Stored
repeat values do not advance counters or produce timing. ``DI0_STP_REP_4``
at ``0x02640154`` stores the two documented 12-bit repeat fields for counters
7 and 8; ``DI0_STP_REP_9`` at ``0x02640158`` stores counter 9's 12-bit
repeat field. The captured Linux driver clears these words during display
cleanup. Their reset is zero and reserved bits read zero. They remain storage
only and do not advance counters or produce timing. Other step-repeat
registers remain unimplemented.
``DI0_SCR_CONF`` at ``0x02640170`` stores the documented 12-bit screen-height
field, with zero reset and reserved bits reading as zero. The target reads
``0x0000031f``. The captured Linux display path writes this word during sync
setup. Stored values do not calculate VSYNC, perform anti-tearing, or affect
display timing.
The shared CCM derives the target-used LDB DI0 serializer-root clock
separately from the divided IPU1 DI0
pixel clock, which is connected to the partial IPU. The captured route produces
352 MHz at the serializer root and 50,285,714 Hz at IPU1 DI0. These clock
outputs do not configure or execute a display pipeline. The IPUv3H CPMEM
window stores the 160 rows of five 32-bit channel-parameter words at the
documented 32-byte stride; reserved padding words remain unimplemented. The
captured IPU driver writes and reads this memory while configuring framebuffer
channels. ``IPU_MEM_RST`` clears this modeled CPMEM when enable bit 2 and START
are written. The shared IPU also stores ``IDMAC_CHA_EN_1/2`` and the buffer
ready maps for channels 0–63. ``IPU_GPR`` bits 31–28 select write-one-to-clear
or write-one-to-set behavior for these maps. The register also stores its
documented alternate-map selectors, DI clock acknowledgment, channel-2 ready
selectors and general-purpose bits. Only the four buffer-ready maps described
above have ready-bit storage; alternate and channel-2 maps have no storage or
processing. The captured Linux driver writes ``0xf0300000`` to select W1C for
the four modeled maps. This is register state only:
QEMU does not process a channel or clear its ready bits on transfer. The
manual-defined read-only ``IPU_CUR_BUF_0/1`` words are mapped at their
documented addresses and remain at reset value zero; QEMU does not advance
them or select a framebuffer page. The physical target returned zero from
``IPU_CUR_BUF_0`` in eight reads while fb0 was active.
The 15 ``IPU_INT_STAT`` words are mapped at ``0x02600200`` through
``0x02600238`` with manual-defined per-register W1C and reserved-bit masks,
and zero reset. Round242 adds the captured channel-23 NFACK source: with the
1024x600 RGB32 CPMEM mode, 4096-byte stride and IDMAC channel 23 enabled,
status register 3 bit 23 latches at the target's measured 44 Hz frame period.
``IPU_INT_CTRL_3``
gates the level-sensitive ``sync_irq`` output, wired to GIC input 6 (guest SPI
38); W1C clears the pending cause. The timer and pending status migrate, and
system reset cancels the timer and clears the cause. The model does not execute
DI waveforms or general IPU timing.

Round243 also latches ``IPU_INT_STAT_1[23]`` as the captured
``IPU_IRQ_BG_SYNC_EOF`` cause at this modeled frame boundary. The captured
Linux driver assigns IRQ 23 to background-sync EOF and uses it for framebuffer
flip completion. ``IPU_INT_CTRL_1[23]`` gates the same wired sync IRQ; EOF and
NFACK remain independent W1C causes, so clearing one leaves the other pending.
This uses the measured NFACK frame period as the model's frame boundary; an
independent target EOF frequency measurement is not available. The focused
qtest covers event timing, enable gating, IRQ coexistence, W1C, reset, and
migration. A separate page-flip test now exercises the guest buffer-ready path
and verifies current-buffer progression, ready-bit consumption, EOF completion,
and the resulting QMP screenshot.

The live Unit111 probe observed channel-23 bit 23 set in status registers 1, 3,
7 and 13, and ``0x00ff400c`` in register 15; eight later read-only samples
retained bit 23 in registers 1, 3, 7 and 13. This supports the active NFACK
source but does not identify every other cause. Other IPU interrupt events,
DMFC FIFO behavior, DC/DI timing, current-buffer/page progression, LVDS bit
serialization and electrical outputs, and panel timing remain unsupported.
The IPU provides a bounded host-display scanout of the active background
framebuffer; it does not model the LVDS signal or panel timing.
A fresh read-only Unit111 snapshot confirms the display path is configured:
``fb0`` is ``DISP3 BG`` at ``U:1024x600p-44``, 32 bits per pixel, virtual
size 1024x1200 and stride 4096, with blank state 0. The ``mxc_sdc_fb`` driver
also registers ``fb1`` as ``DISP3 FG``, but that sample reports no current mode
for it. The IPU1 DI0 and LDB DI0 divided clocks are enabled at 50,285,714 Hz;
the LDB DI0 root is enabled at 352 MHz. The sampled GIC IRQ38 count is
cumulative and does not identify an IPU interrupt cause. The query did not
read framebuffer pixels. Round239 verifies QEMU output from the captured Linux
framebuffer path; the target query does not identify pixel contents or an
active foreground overlay.
The 1024x1200 virtual height provides two visible 1024x600 framebuffer pages,
while the captured driver cycles three IPU buffers for channel 23
(``MEM_BG_SYNC``). A read-only live register sample observed DB mode off and
TRB mode bit 23 on, with the triple-current selector at buffer 0. The driver
marks individual buffers ready before waiting for flip completion.
Round239 adds a display surface for enabled ``MEM_BG_SYNC`` channel 23. It reads
the CPMEM width, height, stride, PFS and EBA fields, and uses stored DB/TRB
selectors and current-buffer status to choose a page. The implementation
supports the captured PFS 7 interleaved RGB32 format and validates the selected
guest RAM range before fetching it. Display refresh tracks guest RAM changes.
When channel 23 is disabled or its configuration is invalid, the host console
retains the last valid surface; qtest verifies both disabled IDMAC and an
unsupported PFS value. This emulator policy is not established as the physical
IPU's blanking behavior.
For PFS 7, scanout reads the eight-bit R/G/B component offsets from CPMEM
``OFS0..OFS2``. It supports the captured BGR32 layout (``OFS=8,16,24``) and the
RGB32 layout (``OFS=24,16,8``) that Linux programs after changing fb0's
``fb_var`` bitfields. Before this correction, scanout always read R from bit 16
and B from bit 0; after the XTS driver changed CPMEM from ``0x6208`` to
``0x2218``, QEMU displayed the rendered surface with red and blue exchanged.
The focused ``ipu-scanout`` and ``ipu-scanout-rgb32`` qtests now check both
layouts against the same independent RGB pixels, including stride padding and
guard bytes.
At the captured 44 Hz channel-23 frame boundary, QEMU consumes a ready buffer
different from the current one when double- or triple-buffer mode is enabled,
updates the read-only current-buffer selector, and invalidates the host scanout
before raising EOF/NFACK so the next display refresh fetches the selected page.
The behavior is limited to channel 23. Other channels, foreground composition,
and DC/DI timing remain unsupported. The physical target's exact EOF cadence is
not yet confirmed. The third scanout buffer uses the CPMEM channel-69 address.

The focused ``came-xts7/ipu-scanout`` qtest configures CPMEM and IDMAC through
MMIO, writes a known 4x2 RGB32 frame into guest RAM, captures the QEMU console
with QMP ``screendump``, and compares every RGB pixel. The
``came-xts7/ipu-fb-page-flip`` test configures the captured 1024x600 triple
buffer, marks buffers 1 and 2 ready in turn, and checks that each frame selects
the requested page, clears its ready bit, and changes the screenshot's top-left
pixel. It also checks that the first flip raises the enabled EOF interrupt.
The migration test verifies both triple- and double-buffer selectors survive
migration after a flip, then return to reset values after reset.
Round239 also boots the
byte-exact kernel and DTB extracted from captured p1 with the complete captured
eMMC user area and original command line. A QEMU snapshot mounts the original
p2 and normal init reaches the CAME XTS splash screen. The 1024x600 capture is
``output/round239-original-fw-screen.png``. The kernel SHA-256 is
``63239b48c2dee19190aba83b1b6ed3cf4b40ee1bb501e8418ee9f4b3b685d6d1`` and the
DTB SHA-256 is ``57b88128ca6add148b032f22610d5e1b75aa0c171e251eb0be7eb43f01c957d5``.
This verifies framebuffer scanout and the captured startup splash; it does not
verify EGLFS rendering, Vivante 3D output, or touch. With channel-23 buffer
consumption enabled, a later original-firmware capture reaches the MegatronUI
launch marker but shows a black screen. The final-hash Round247 trace records
nine FE submissions, each using the driver's WAIT/LINK ring setup, and no
completion or DRAW_2D or BIT_BLT events. The qtest proves page progression,
but this firmware capture does not prove that MegatronUI pans a rendered page.
Round248's refreshed capture still has a black screen and the same nine
WAIT/LINK submissions. The kernel logs three
``GPU[1] hang, automatic recovery`` events;
the EGLFS foreground diagnostic loads the Vivante integration plugin, then
exits with status 134 before any draw command is observed. This points the next
investigation at Galcore/EGLFS initialization and FE idle handling; it does
not yet identify a supported render packet to add.
The shared SoC also maps the SDMA window at ``0x020ec000`` and
connects GIC SPI 2. Its partial ``TYPE_IMX6_SDMA`` child retains the captured
host initialization words, 32 channel priority registers and 48 event-enable
registers, with source-defined masks and explicit reset-zero policy. A bounded
synchronous channel-0 helper reads one CCB and buffer descriptor from guest
memory and implements the ``C0_SET_PM`` program-memory copy and the TRM-defined
``C0_GET_PM`` inverse used for qtest readback. It also supports the bounded
``C0_SET_DM`` (``0x01``) and ``C0_GET_DM`` (``0x02``) copies to and from the
documented 8 KiB data-memory range at word addresses ``0x0800..0x0fff``; these
commands count 32-bit words. The manual maps the instruction and data views to
the same RAM; for example PM address ``0x1800`` aliases DM word address
``0x0c00``. The captured Linux driver uses SET_DM to copy channel contexts,
which this model stores without applying them to active channels. A successful
descriptor clears Done; descriptors with their interrupt flag set raise
``H_INTR[0]`` and GIC SPI 2, which the guest clears with W1C. This does not
execute SDMA scripts, install contexts, schedule other channels, route
peripheral requests or provide a general DMA engine. PM/DM reset to zero by
explicit QEMU policy. The exact expected firmware file was absent from
the inspected p2 root partition. A diagnostic QEMU boot's 932-short channel-0
transfer was dumped from guest RAM and exactly matches the RAM-code payload in
the NXP Linux 3.14.28 branch's version 3.1 firmware candidate. This establishes
which candidate was present in that QEMU guest run; it is not a byte capture
from the physical XTS7. The physical device reports firmware version 3.1, but
its firmware bytes have not been read. The model still copies bytes and does
not execute them; qtests use synthetic descriptors and do not claim a captured
script payload. SSI behavior is partial: TX0 and two-channel TX1 occupancy and
status, RX0/RX1 decoded-word FIFO/status, bounded FIFO0/FIFO1 transmit and
receive IRQs, and TX/RX DMA-request levels are modeled. SIER.TDMAE selects
TFE0/TDE0 and, in two-channel mode, TFE1/TDE1 according to FIFO enables; its
single QEMU output keeps the legacy name ``tx0-dma-req``. RDMAE selects
RFF0/RFF1 for enabled receive FIFOs and RDR0/RDR1 for disabled receive FIFOs.
FIFO1 RX input is host-injected and requires two-channel mode; actual target
snapshots show its count at zero. The
captured ``dmas`` list maps RX0 to SDMA event 37 and TX0 to event 38; the
separate ``fsl,ssi-dma-events`` tuple lists TX0 then RX0. Neither request output
is consumed by SDMA scheduling: the board connects each output to the matching
event input. The captured CHNENBL mapping sets the selected channel bits in
guest-visible EVTPEND, and EVT_MIRROR2 reports events 37/38 until read. The
model does not schedule a channel or move a payload.
Serial framing and clock generation, FIFO1 shifting, other IRQ/DMA sources,
SDMA payload transfers, and codec audio remain unmodeled. The live target has
both ALSA PCM directions in ``RUNNING`` state. The queried procfs/debugfs paths
expose no SDMA debugfs tree, channel descriptor/progress, script PC, or sample
bytes. This confirms stream
activity without proving per-channel transfer or an audio payload route. No
captured PCM stream or physical RX sample is available.

The SDIO model supports card discovery, the observed vendor/product identity,
chip-version reads, the driver's two page selectors and sparse memory-backed
accesses across all four 4 KiB pages in each 16 KiB logical program-memory and
shared-DMEM range. The model uses fixed function-1 apertures at ``0x4000`` and
``0x8000``. It also supports generic interrupt delivery when the card reports
a pending function and the guest enables it in CCCR ``IENx``. The interrupt
status and signal-enable gates use the existing SDHCI model. Physical valid
selector limits and memory extents, firmware download, loader execution,
HIP/shared-buffer behavior, firmware-generated causes, interrupt-period
timing, WLAN packets and networking remain unmodeled. For the UF60xx identity,
the card accepts the five documented clock-startup register words and stores
debug command, processor-select, and four mailbox words. MAILBOX2 aliases the
SDIO HIP handshake and clears when function 1 is reset. These accesses do not
start clocks or processors; firmware is not executed and the untouched MAILBOX1
default is zero, so Linux normal-init still cannot complete wireless
initialization. Guest writes to mailbox words are retained as register state. The
``pending-functions`` QOM property is a host-side stimulus for qtest and
controlled experiments. A supplied eMMC root-partition image contains six
CSR UniFi firmware files whose hashes match an earlier live-target inventory.
Static analysis of the exact target ``unifi_sdio`` module identifies
``unifi-sdio/ap.xbv`` and ``unifi-sdio/staonly.xbv`` as firmware request
paths, selected by a private mode byte. The file carrying patch ID 1727,
``staonly.xbv``, is a strong candidate for the runtime patch, but the live
branch selection, request, and bytes transferred to the card were not
observed. This provenance does not define additional SDIO behavior. The
current physical target is bound to Linux driver ``unifi`` on SDIO function
``032a:0007``. Its initialization log reports chip version ``0x3a22``,
firmware protocol 9.1, build 1089 (2010-10-05), and patch 1727. A read-only
runtime snapshot shows ``wlan0`` up, a zero wireless status field and changing
receive/transmit counters; the available tools do not establish association,
packet contents or successful forwarding. The driver log also reports
malformatted SNAP headers and discarded unknown frames. These observations
confirm that the archived patch-1727 file is consistent with the live firmware
identity, but do not prove which path was selected or which bytes were
downloaded. These runtime observations do not add firmware, HIP or packet
behavior to the model. A 2026-12-11 read-only sample reports ``wlan0`` operstate
``up``, carrier 1, wireless quality fields ``23 / -68 / -92``, and cumulative
interface counters of 469080 RX packets, 15147 TX packets, 78365099 RX bytes
and 17334925 TX bytes; its RX error counter is 4323. The matching SDIO driver
is bound, but this snapshot does not identify the peer, associate the
accumulated MMC IRQ count with Wi-Fi traffic, or show successful packet
forwarding. The target lacks ``iwconfig`` and ``ifconfig``. A fresh
2026-12-12 read-only inventory again finds SDIO ``032a:0007`` bound to
``unifi`` and ``wlan0`` operstate ``up`` with carrier 1. ``/proc/net/wireless``
reports status ``0000`` and quality/level/noise ``24 / -65 / -90``;
``/sys/class/net`` counters report 20810 RX and 1546 TX packets, 3616721 RX
and 288814 TX bytes, 6001 RX drops and one TX drop. The route and ARP tables
contain a default route and neighbor entries on wlan0. The target lacks
``iw``, ``iwconfig``, ``ip`` and ``ifconfig``. These software-visible values do
not reveal packet contents or prove application forwarding; the route and ARP
state do not establish the protocol/firmware path. They add no firmware, HIP or
network packet behavior to the model. Read-only module state shows
``patch_mode=0``; the exact module describes this parameter as the initial
patch mode, but neither its runtime mapping to the private firmware-selection
byte nor a requested firmware path is exposed. The read-only
``/proc/driver/unifi1`` report shows the running patch 1727 and HIP 9.1, with
buffer geometry and cumulative SDIO-byte and card-interrupt counters. It does
not report the requested XBV filename, transferred bytes per request, or
card-side interrupt causes. No UniFi-specific debugfs entry is present. This
does not identify the loaded image path or its transfer sequence. A fresh
Round167 read-only SSH snapshot again verified the installed ``ap.xbv`` and
``staonly.xbv`` files by SHA-256 against the archived target copies; it still
does not expose which file the driver requested or what bytes reached the
card. This adds firmware-file provenance, not a card-side response contract.
The clock/calendar model supports BCD time and date registers. Both remain
partial models of their corresponding physical devices.

Boot options
------------

The machine supports direct kernel loading through QEMU's ARM Linux loader.
Supply the board device tree separately. The captured Linux command line uses
UART4 as ``ttymxc3``; the fourth ``-serial`` option routes it to the terminal.
The example attaches an eMMC image at USDHC3:

The image uses QEMU's packed eMMC layout: boot0, boot1, RPMB, then the user
area. The captured boot0, boot1 and user-area exports can be combined with a
zero-filled RPMB extent using the repository helper:

::

   scripts/mkemmc.sh -b /path/to/mmcblk2-boot0.bin:2M \
       -B /path/to/mmcblk2-boot1.bin -r /dev/zero:512K \
       /path/to/mmcblk2-user-area.bin /path/to/emmc.img

The target's RPMB payload is unavailable because it requires authenticated
access. This command establishes the correct capacity and offsets, but the
zero-filled RPMB content is only a placeholder.

::

   qemu-system-arm -M came-xts7 -m 512M -smp 1 \
       -kernel /path/to/zImage -dtb /path/to/came-xts7.dtb \
       -append "console=ttymxc3,115200 root=/dev/mmcblk2p2 rootwait" \
       -drive file=/path/to/emmc.img,if=sd,index=2,format=raw \
       -display none -monitor none \
       -serial null -serial null -serial null -serial stdio

For a deterministic supplied-DTB probe/init smoke boot, use the captured
kernel and DTB with a read-only root and marker init:

::

   qemu-system-arm -M came-xts7 -m 512M -smp 1 \
       -kernel /path/to/uImage -dtb /path/to/uImage.dtb \
       -append "console=ttymxc3,115200 root=/dev/mmcblk2p2 ro rootfstype=ext4 \
       rootflags=noload rootwait init=/bin/echo -e \
       \\x43\\x41\\x4d\\x45\\x5f\\x58\\x54\\x53\\x37\\x5f\\x55\\x53\\x45\\\
       \\x52\\x53\\x50\\x41\\x43\\x45\\x5f\\x52\\x45\\x41\\x44\\x59" \
       -drive file=/path/to/emmc.img,if=sd,index=2,format=raw,snapshot=on \
       -nic none -display none -monitor none \
       -serial null -serial null -serial null -serial stdio

The success markers are one active CPU, the read-only ext4 root mount and
the post-mount ``CAME_XTS7_USERSPACE_READY`` output from ``/bin/echo``. The
marker confirms kernel boot progress with
the GPU node enabled, not successful rendering or display.

The original supplied-DTB boot before Round 205 reached eMMC partition
enumeration but did not mount p2. The diagnostic DTB that disables the
graphics/display path reads eMMC p2, mounts ext4
read-only, probes SGTL5000 revision ``0x11``, maps it to SSI1, registers ALSA
card ``imx6q-icore-sgtl5000``, and emits the configured userspace marker.
That diagnostic boot does not model the disabled graphics/display path or
prove audio streaming. Firmware or ROM boot is not modeled.

A one-CPU differential boot with only the supplied DTB's GPU node disabled
reads p2, mounts root read-only and reaches the marker. Before the GPU model,
the enabled-node boot timed out while the galcore driver repeatedly polled
reset/idle status. Round 205 maps the GC880 and GC320 windows and supplies the
matching driver's probe/init compatibility path. With that model, the
unmodified supplied DTB boots through one-CPU startup, mounts p2 read-only,
and reaches ``CAME_XTS7_USERSPACE_READY``. Round 206 then boots the same
kernel and unmodified GPU-enabled DTB to an interactive shell after the
read-only root mount. The QEMU devtmpfs exposes
``/dev/galcore`` as character device ``199:0`` and ``/dev/dri/card0`` as
``226:0``. Read-only SSH finds the same device numbers on the physical target,
alongside ``/sys/bus/platform/devices/130000.gpu`` bound to the ``galcore``
platform driver, a devtmpfs-mounted ``/dev``, and the DRM init message. The
pinned Linux driver calls ``gckGALDEVICE_Construct()`` and
``gckGALDEVICE_Start()`` before registering the galcore character device and
creating its device node. This confirms the supplied-DTB QEMU probe reaches the
registration path. It does not establish target register equivalence, GPU work,
or rendered output. The early QEMU shell does not mount procfs/sysfs, so those
interfaces are not used as evidence in this probe. To repeat the check, use the
supplied-DTB boot command above with ``init=/bin/sh`` in place of the echo init;
after the root mount, run ``ls -l /dev/galcore /dev/dri/card0`` at the shell.
The init-shell probe is diagnostic and uses the eMMC snapshot.

Round 207 extends the supplied-DTB shell probe through a read-only open and
close of ``/dev/galcore``. The captured Linux ``drv_open`` allocates per-file
state and attaches the process to the present GPU kernels; ``drv_release``
detaches it and runs its normal last-client event/power cleanup. QEMU prints
executed ``CAME_XTS7_GALCORE_OPEN_OK`` and
``CAME_XTS7_GALCORE_CLOSE_OK`` markers after the read-only root mount. The
probe issues neither galcore ioctl and submits no userspace GPU workload. The
release callback still runs driver cleanup, so this is not an assertion that
the GPU block is untouched. The physical node was not opened; only the
Round206 target registration observation is read-only. This QEMU result does
not prove target open success, ioctl or command execution, DMA/MMU, GPU
rendering or full 3D acceleration. To repeat the check, boot to the
interactive shell as above, disable terminal echo, then open and close a file
descriptor with ``exec 3</dev/galcore`` and ``exec 3<&-``. This exercises the
driver's process attach and release callbacks without issuing a galcore ioctl.

The matching Linux 3.14.28 Vivante driver source identifies the DT resources as
separate 3D and 2D register regions at ``0x00130000`` and ``0x00134000`` with
IRQs 9 and 10. The matching Linux reference manual identifies the i.MX6Solo
cores as Vivante GC880 (3D) and GC320 (2D). Its version banner
``Galcore version 5.0.11.25762`` is printed before device construction, so the
captured banner does not prove that GPU initialization completed. The supplied
DTB boot log reports that the optional VG clock is unavailable; the target
DTB does not provide the clock name requested by that driver. The available
i.MX6 reference manual describes the GPU blocks but does not specify their
internal Vivante register reset values. The matching vendor driver queries the
chip-feature, minor-feature, and chip-spec registers while identifying each
core. Round 206's device-node check confirms the driver registration path under
QEMU. A read-only target debugfs sample reports GC880 model/revision
``880/0x5106`` and GC320 ``320/0x5007``; it shows an idle GPU and does not
capture a command buffer. Round 260 supplies the read-only feature and
specification words from the Etnaviv i.MX6 DualLite GC880/GC320 profiles, whose
model/revision pairs match that target sample. In particular, the GC880 profile
advertises its 3D pipeline while GC320 does not. The test checks both cores'
feature and spec words, write protection, and persistence across reset. The
target registers were not read directly; the evidence is the matching
model/revision profile and driver query path. This corrects QEMU's previous
all-zero feature response, but does not implement the GC880 3D drawing engine
or prove EGL context creation. Round 208 adds a
bounded GC320 front-end command subset: guest RAM command buffers may load the
GC320 2D-engine state with ``LOAD_STATE``, skip ``NOP``, and stop on ``END``.
The current DMA address advances to the 64-bit-aligned end of the stream, and
loaded state is visible through the GC320 register window. Round 209 adds the
FE ``DRAW_2D`` rectangle packet and a bounded solid-clear operation for clipped,
linear X8R8G8B8 destination pixels in guest RAM. It requires the PE1.0 clear
byte mask to select every byte and both clear-pattern words to match;
unsupported formats and state are rejected. Round 223 adds PE1.0 R5G6B5
rectangle clear with 16-bit guest-memory writes, clipping and the same bounded
pixel budget; it leaves other formats unsupported. Qtests cover both pixel
formats, clip/sentinel behavior, unsupported state, reset and migration of the
existing GPU state. These qtests do
not prove that the captured Linux userspace submits these commands. Round 210
adds a bounded GC320 ``BIT_BLT`` source-copy subset: clipped linear X8R8G8B8
rectangles copy from an absolute source origin with the PE1.0 ROP2 source-copy
code. It rejects source-row overrun, overlapping source/destination address
spans, other formats, alpha blending and rotation. Qtests verify copied pixels,
clipped sentinels, rejected ROP/ranges, reset and migration. The target has no
captured command buffer, and this integration boot does not submit ``BIT_BLT``.
Round 224 extends this same source-copy operation to matching R5G6B5 source and
destination surfaces, preserving clipped 16-bit guest pixels and rejecting
source-row overruns before any write. It adds no format conversion or new device
state; the target command stream remains uncaptured.
Round 225 adds PE1.0 A8R8G8B8 CLEAR and matching-format source-copy BIT_BLT,
preserving the 32-bit alpha/color word in clipped guest-memory pixels. YUY2
CLEAR format code 7 remains unimplemented by this QEMU subset. These format tests
do not establish that the target Linux driver submits these operations.
Round 226 adds matching-format YUY2 source-copy ``BIT_BLT`` when horizontal
source-origin, rectangle and clip edges are even, so each copied span contains
complete two-pixel 4:2:2 pairs. It copies raw bytes without conversion; YUY2
CLEAR and captured target workloads remain unsupported or unverified.
Round 227 extends the matching-format 16-bit source-copy path to GC320 format
codes 0--3 (X4R4G4B4, A4R4G4B4, X1R5G5B5 and A1R5G5B5) and UYVY code 8. These
formats copy raw pixels with clipping and the existing bounds and completion
checks; UYVY shares YUY2's even-pair boundary checks. No conversion or CLEAR
support is added for these formats, and target Linux submission remains
unverified.
The GC880 front end now fetches command words through its configured 4 KiB or
64 KiB MTLB/STLB mapping, and follows bounded ``LINK`` commands (opcode 8) to
successor command segments. LINK's prefetch field counts 64-bit words; all
segments share a 4096-word emulator submission bound. A linked LOAD_STATE can
update the small MMU/semaphore state whitelist and END advances the completion
pointer in the linked GPU virtual address space. Invalid links and failed
translations leave the last completion unchanged. Qtests cover direct and
translated links, malformed packets, reset and a linked submission after
migration. This is command-fetch and limited state progress only: FE/PE timing,
MMU cache-flush behavior, general 3D state, rendering, interrupt causes beyond
the modeled EVENT packets, and a successful target GPU workload remain
unverified.
Round214 and Round215 marker-boot diagnostic logs are historical: they record
submitted GC880 and GC320 FE commands with opcode 7 rejected as unsupported
before the WAIT/LINK implementation. Round216 adds bounded GC320 WAIT/LINK
support, but those historical logs and the current boot marker do not prove a
successful Linux GPU workload or rendered output. The clock-parent error and
unavailable optional VG clock remain target integration gaps; the GPC power
control does not repair the captured clock-parent request or prove that the
captured Linux driver submits a workload.
The GC880 FE now decodes opcode 7 WAIT headers (including their 16-bit delay
field) and recognizes the vendor driver's WAIT(200)/LINK-to-self idle queue.
It parks the DMA pointer at that loop so guest software can replace WAIT with a
LINK to queued commands; the linked segment is fetched by the existing FE path.
While parked, IDLE reports all required pipeline-idle bits, and the FE DMA
pointer remains in the driver's wait/link range. A new FE submission clears
that parked status. Round 219 connects the CCM CCGR1 GPU2D/GPU3D core gates to
the GC320/GC880 front ends; a submission while its gate is closed is dropped
without DMA progress or an event, and the guest can resubmit after enabling
the gate. An enabled core clock carries the target-observed effective rate of
528 MHz; a closed gate stops the output. Dynamic mux/divider programming,
AXI/shader dependencies and detailed GPC power sequencing are not modeled;
GPC power requests synchronously gate new FE submissions and are documented
above. SRC_SCR GPU2D/GPU3D software-reset requests pulse the corresponding core
reset and self-clear, leaving the other core's state and IRQ intact. The
qtests cover independent gating/reset and migration of a closed GC880 gate.
When the core clock is stopped, its IDLE register reads zero; while the clock
is enabled and the FE is parked, it reads ``0xff``. This matches a read-only
GC880 IDLE sample of zero on the physical target while both GPU core gates
were disabled. The sample does not establish IDLE values for other power or
reset states. Round248 tests both clock-gated cores, the parked-to-gated-to-
clocked GC880 transition, and migration with the GC880 clock stopped.
Round214 and
Round215 logs showed the GC320 opcode-7 path rejected as unsupported; Round216
adds only bounded GC320 WAIT/LINK support. A supplied-DTB boot marker does not
prove a successful Linux GPU workload or 3D rendering.
The Vivante FE driver appends commands by replacing its parked WAIT packet in
guest RAM; it does not ring another MMIO doorbell. While a GC880 or GC320 FE is
parked, the model checks that packet every virtual millisecond and resumes the
queue when it becomes a LINK. The GC320 qtest verifies that the linked command
clears guest pixels, and the GC880 qtest verifies command completion and the
captured event IRQ, in each case without a second FE MMIO write. Reset cancels
the poll; migration restores it for a parked queue. This is bounded front-end
queue progress, not GC880 rendering.
Round 262 extends the captured GC880 startup context through the driver's
texture reset blocks: 12-word blocks at ``0x2000``–``0x2240`` and
``0x2400``–``0x2740``, plus the 12 single-word LOD0 reset states at
``0x2c00``–``0x2ec0``. Values are constrained to the vendor context image
(zero, except the ``0x21c0`` block's ``0x00321000``). The FE qtest checks those
state writes, queue completion and the captured IRQ. An additional captured
10-word zero block at state ``0x1678`` is accepted based on the active FE
command buffer dump. The captured 1024-word zero blocks at ``0xc000`` and
``0xd000``, followed by the driver-defined 1024-word vertex and fragment
uniform blocks at ``0x5000`` and ``0x7000``, are retained in GC880 context
storage, outside the 16 KiB MMIO register aperture; the storage is reset and
migrated with the device. Zero in the LOAD_STATE count field is decoded as
1024 words. The captured four-word zero initialization at pixel-engine state
``0x1400``, seven-word zero block at ``0x1414``, and single zero state at
``0x1434`` are also accepted, along with the ``0x1454`` three-word block
``0, 0, 0x10`` and ``0x14a8`` four-word block ``UINT32_MAX, UINT32_MAX, 0, 0``.
The captured pixel-engine state writes at ``0x14a0``–``0x14b8`` and zero block
at ``0x1580`` plus composition state ``0x3008`` are constrained to the vendor
values. The original UI's first post-initialization state packet updates
``0x14a4`` from ``0x000e400c`` to captured ``0xfffffbff``; QEMU applies the
documented mask bits for the ``LOGIC_OP`` fields, preserving the copy operation
and setting the captured bit 11. A later ``0x000e406c`` update is accepted, but
its additional bits remain uninterpreted. The qtest checks the masked field
result and queue completion. The single-pixel-pipe branch also submits a zero
block at ``0x1460``
and zero states at ``0x1430``, ``0x1410``, ``0x1480``, ``0x1500``, ``0x1520``
and ``0x1540``; qtest covers these. The qtest
also checks the five-word zero resolve block at ``0x1604`` and the zero states
at ``0x1620`` and ``0x1630``, then checks both zero initialization and the
captured ``0x55555555`` fill-value block at ``0x1640``. This value is inactive
for the tested copy configuration. It also checks zero states at ``0x163c``,
``0x16a0``, and ``0x16b4``. It submits the
startup sequence through these states. It also checks the captured
``MEM_CONFIG`` values ``0x00200000``, ``0x22`` and ``0x63`` at ``0x1654``, the
captured color and depth tile-state blocks at ``0x1658``/``0x1664``, and the
merged 24-word zero block at ``0x1720``.
After that context restore, the original Qt process submits PA state
``0x0a2c`` with captured value ``0x34000001``. Etnaviv names this
``W_CLIP_LIMIT`` but does not document its fields; QEMU stores only this exact
captured value. The qtest checks that write and subsequent FE completion. No
meaning is inferred for the individual bits. The next observed PA state is
``FLAGS`` at ``0x0a88`` with value ``0x01000000``; QEMU retains this exact
captured value. Etnaviv marks bit 24 as undocumented for this core family. The
next captured PA update sets ``SYSTEM_MODE`` at ``0x0a28`` to ``0x11``, the
documented OpenGL mode; QEMU accepts this alongside startup zero. The captured
FE programs semaphore and stall-token state ``0x705`` (RA to PE); this is a
separate GPU-engine synchronization state, not an FE STALL packet. The FE next
selects A8R8G8B8 source/destination formats in resolve configuration
``0x1604 = 0x606`` and sets both resolve dither words at ``0x1630`` and
``0x1634`` to ``UINT32_MAX``. The original command trace next writes
``RS_EXTRA_CONFIG`` at ``0x16a0`` with value ``0x00100000``. QEMU retains this
captured value; its AA and endian fields remain zero for the supported
little-endian path. Bit 20 is preserved without assigning it a meaning. The
qtest checks this state together with resolve output and event completion/IRQ.
The captured Vivante HAL context then submits zero at per-pipe resolve offset
``0x1700``. The HAL emits this zero setup for multiple-pipe or HALTI1 hardware;
the Etnaviv register description marks nonzero X/Y offset fields as guesses.
QEMU accepts the captured zero value and keeps nonzero offsets unsupported. The
copy qtest places this state before the resolve kicker and checks guest pixels
and completion/IRQ.
The GC880 resolve engine now copies linear A8R8G8B8 rows when
the guest sets source/destination addresses and strides, a nonzero window size,
and writes a value with bit 0 set to the resolve kicker at ``0x1600``. The
captured firmware value is ``0xbadabeeb``. The implementation bounds
the copy to 1,048,576 pixels, translates source and destination rows through
the GPU MMU, snapshots the bounded source image before writing, and leaves
stride padding untouched. This preserves source pixels when source and
destination ranges overlap or alias through the GPU MMU. The qtest checks
copied guest pixels, overlapping rows, stride padding, the FE completion
pointer, and command IRQ. The engine
also performs the captured single-value A8R8G8B8 clear mode when clear control
is ``0x0001ffff`` and the active pixel pipe's fill word matches. QEMU
currently reports GC880 ``CHIP_SPECS0=0x90108868`` (zero in the pixelPipes
field), so the captured HAL falls back to one. Physical target debugfs reports
GC880/revision but does not expose CHIP_SPECS0. The original firmware clear
stream writes only ``FILL_VALUE[0]`` at ``0x1640``. A qtest
uses that single write and verifies fill pixels, preserved stride padding,
completion, IRQ and reset. Other formats, format
conversion, downsampling, other tiled surfaces, alternate clear modes and
tile-status processing remain unsupported. The captured XTS7 resolve path is
also modeled for a 1024x600 supertiled A8R8G8B8 source to a linear A8R8G8B8
destination. It accepts ``CONFIG=0x20000686``, ``SOURCE_STRIDE=0x80004000``,
``DEST_STRIDE=0x1000``, and the captured R/B swap bit; it reuses the renderer's
64x64 supertile address mapping, snapshots the tiled source before writing,
accepts the captured ``EXTRA_CONFIG=0x00100000``, and applies the channel swap
while producing linear pixels. A focused qtest
feeds the frame695 rendered surface through that setup, compares all 614,400
pixels, checks source and destination guards and decoy memory, then verifies
the FE END pointer and EVENT IRQ. It also rejects an uncaptured zero extra
configuration. Other dimensions, stride encodings, alternate extra
configurations, multi-pipe layouts, tiled destinations, and tile-status effects remain
unsupported. The accepted fields are the documented
Vivante ``RS_CONFIG``, source/destination address and stride, ``WINDOW_SIZE``,
``CLEAR_CONTROL``, ``FILL_VALUE``, captured ``RS_EXTRA_CONFIG``, and zero
resolve-pipe offset state. A bit-0-clear kicker is consumed without starting a
resolve, so the FE can continue to END without changing destination memory.
The captured FE stream also writes zero to byte offset ``0x3fffc``, the final
aligned word address expressible by its 16-bit LOAD_STATE word index. Vivante
reverse-engineering notes describe a 256 KiB state space; QEMU accepts only
this exact zero write at the terminal address and consumes it without mapping
it to a modeled functional register. The qtest verifies that EVENT/END and its
IRQ follow; nonzero writes remain unsupported. This does not imply support for
the rest of the unmodeled high state range.
The subsequent captured stream writes ``0x0000a000`` to GC880
``COLOR_AUTO_DISABLE_COUNT`` at ``0x1674``. The captured HAL initializes the
same state to zero. QEMU stores zero and this exact captured value in the
existing GPU register bank, rejects other FE values, and migrates the state
with that bank. This models state readback and FE progress only; color
compression and auto-disable counter effects remain unsupported. Round 263
extends the tile state used by the captured FE stream: the three-word color
block at ``0x1658`` accepts the captured status base ``0x2c880000``, surface
base ``0x2c600000`` and clear value zero, followed by ``MEM_CONFIG`` values
``0x22`` and ``0x63`` around the three-word depth block at ``0x1664`` (status
base ``0x2c882800``, surface base ``0x2c895000`` and clear value
``0xffffff00``). Base addresses must be 64-byte aligned. Round 271 implements
bounded color fast-clear materialization for the captured single-pipe surface
path. Round 286 also accepts the captured ``TS_MEM_CONFIG=0x43`` combination
and materializes both color and depth clear tiles during a supported indexed
draw, updating their two-bit status entries from clear to dirty. A focused
qtest checks guest surface contents, untouched samples and guards, FE END, and
the completion IRQ. The depth-compression bit is retained as configuration;
the internal compression/cache representation remains unsupported. Round 287
also accepts the captured depth-only ``TS_MEM_CONFIG=0x41`` mode. Its frame695
qtest verifies color output continues, depth clear tiles are materialized and
marked dirty, the color status remains clear, and the FE reaches END and the
completion IRQ; the GPU migration qtest also retains ``0x41``. The original
firmware replay advances beyond ``0x41`` to the next unsupported value
``0x0``; this does not establish full application rendering or
depth-compression behavior.
Round 288 accepts the captured disabled ``TS_MEM_CONFIG=0x0`` mode and runs
the same indexed draw through the direct color/depth path. The qtest verifies
color and depth surface writes, unchanged tile-status maps, FE END, EVENT IRQ,
and migration readback. The normal firmware trace records 10 instanced draws
and no later unsupported GPU state, but the captured screen is black; a Qt
homescreen is still not established.

Round 289 accepts the captured GC880 ``PA_W_CLIP_LIMIT`` value
``0x3dcccccd`` (float 0.1) while preserving the captured driver/context value
``0x34000001`` (the register's reset value is zero).
The renderer clips triangles in homogeneous position space
against the configured minimum W before perspective division, interpolating
generated vertices and their varyings. The frame695 qtest keeps its captured
reference-pixel comparison with W clipping enabled. The ``test-gc880-clip``
unit tests exercise a one-below/two-above triangle, both generated edges and
interpolated varyings, plus a fully rejected triangle. The GPU migration test
retains the captured 0.1 value. Etnaviv names this register
``W_CLIP_LIMIT`` but its public description does not define the field
semantics; interpreting the captured float as a positive minimum-W plane is a
bounded implementation assumption, not a claim of full Vivante clipping
equivalence. The original Qt firmware replay passes the prior ``0x0a2c``
rejection, then records 157 instanced draws before the FE rejects a two-word LOAD_STATE at
byte offset ``0x600`` (header ``0x08020180``). The QMP screenshot shows only
status/navigation chrome around a black main panel. The MegatronUI homescreen,
display scanout and touch remain unverified.
The GC880 FE now consumes the captured indexed-triangle ``DRAW_INSTANCED``
packet shape (one instance, zero start index, triangle vertex count divisible
by three, up to 4096 vertices). The FE can then reach the following EVENT and
END, advance its DMA pointer and signal the captured command IRQ. The focused
qtest covers the captured tile state and six-vertex packet plus rejection of a
malformed vertex count. This is front-end command progress only: no vertices,
shaders, texture sampling, depth/color processing or pixels are produced. The
original Qt homescreen remains unverified.
Round 264 accepts aligned four-word vector writes across the GC880 vertex
shader ``VS_UNIFORMS`` bank at ``0x5000``–``0x5fff``. The original Qt trace
submits vectors at ``0x5000`` and ``0x5010`` and a zero singleton at ``0x5040``;
QEMU retains the words in the existing context bank and lets the FE reach
subsequent commands. Three-word and misaligned vector writes and uncaptured
nonzero singleton writes are rejected. This does not execute the shader or
produce pixels; the Qt homescreen remains unverified.
Round 265 accepts the captured three-word GC880 FE-to-VS context block at
byte offset ``0x600`` and retains it in the existing GPU register state. Qtest
checks FE completion, event IRQ, malformed packet rejection, MMIO readback and
migration. The implementation does not fetch vertex streams or execute a
shader; no pixels are produced and the Qt homescreen remains unverified.
Round 266 accepts the captured one-word ``VS_INPUT[0]`` value at byte offset
``0x820`` (``0x00020001``). Qtest checks completion/IRQ, MMIO readback, reset,
migration and rejection of unsupported values and offsets. This stores the
captured input-routing word but does not fetch vertex attributes or execute a
shader; no pixels are produced and the Qt homescreen remains unverified.
Round 290 also accepts the original firmware's two-word FE context packet at
``0x600`` (``0x08002088``/``0x08002188``) and its captured
``VS_INPUT[0]=1`` value. The frame695 qtest submits this context and route in
the command stream before an indexed draw, checks the guest color/depth memory
effects and guard surfaces, then verifies FE completion and EVENT IRQ/ack.
Original firmware now passes the ``0x820`` write and reaches a later
unsupported context value at ``0x6a0`` (``0x8``). Its screenshot shows UI
chrome around a black main panel; the full Qt homescreen, scanout and touch
remain unverified.
Round 267 accepts the captured two-word GC880 FE context packet at byte offset
``0x680`` and retains its guest words in the existing register state. The
captured HAL allocates an eight-word zero-default context block there; the
original firmware packet carries two aligned opaque words
(``0x2c88abe0`` and ``0x2c88ac20`` in this replay). Qtest checks command
completion/IRQ, readback, reset, migration and rejection of other packet
shapes/offsets. The address fields remain opaque and no vertex output buffer
is consumed; the original Qt screen remains black and shader execution is not
implemented.
Round 268 adds nonzero GC880 context handling at byte offset ``0x6a0`` only
for the captured two-word packet with values ``0x10`` and ``0x4``. The HAL
includes this in an eight-word zero-default context block but gives the fields
no named semantics; QEMU stores the values opaquely. The existing generic
zero-valued context writes remain accepted. Focused qtest covers the captured
completion/IRQ, readback, reset, migration, generic zero write, and rejection
of a wrong nonzero value, count and offset. The original firmware advances to
an unmodeled state at ``0x644``; the UI remains black and no shader or pixel
output is claimed.
Round 269 accepts the captured GC880 two-word context packet at byte offset
``0x644``. The target HAL initializes the words at ``0x644`` and ``0x648`` to
zero and assigns no register semantics. QEMU stores the two-word packet as
opaque context state and allows the FE to continue to its following
command/event. Focused qtest checks the captured zero pair and a separate
nonzero storage pattern, completion, IRQ, readback, reset, the existing
one-word zero and four-word zero-restore paths, and rejection of a nonzero
one-word write or adjacent start offset. The original firmware replay and QMP
screenshot remain the acceptance check; no shader execution or pixel output is
claimed.

Round 271 implements a bounded GC880 indexed-triangle draw path in the existing
GPU device. It executes the captured vertex and pixel shader subset, samples
the captured A8 glyph atlas, clips against the captured 16.16 screen/scissor
state, blends the glyph output, and writes it to the captured supertiled
32-bit color surface. The qtest replays two draws from captured MegatronUI
frame 695. The harness keeps the two text draws, replaces other indexed draws
with NOP packets, seeds the tested ROI from the captured pre-draw image, and
rewrites the color fast-clear bit in ``0x1654`` from ``0x63`` to ``0x61`` for
the image comparison. A separate qtest enables ``0x63``, marks a touched tile
clear, and verifies clear materialization and dirty-status update. The image
test compares the resulting 360-by-160 pixel region against the captured
post-draw image (2,498 changed pixels, maximum RGB channel error at most four).
Vertex count, screen coordinates, raster pixel work and shader steps have
explicit per-draw and per-submission bounds. Shader execution is capped at
3.9 million steps per FE run. The captured-frame qtest also submits repeated
draw packets beyond the available vertex span and checks that the FE rejects
them before DMA, then reaches END. Malformed finite coordinates are rejected
before integer conversion. Focused qtest also
accepts the original firmware's captured ``0x0c0c=0x02581111`` and
``0x0c24=0x0258ffff`` scissor values, ``0x1428=0x00100010`` disabled-blend
state and opaque ``0x1460`` values ``0x2c600000`` and ``0x2c890000``, and
verifies FE completion after those writes. This is a narrow captured path, not
general GC880 shader or API support. The diagnostic boot now
completes an initialization command and discovers the SITRONIX ``event0``
device, but submits no 3D draw packets and its Qt homescreen remains black.
Neither visible application rendering nor application-level touch delivery is
established; both acceptance goals remain open.

Round 272 adds GC880 FE writes for the captured color-target base and stride at
``0x1430`` and ``0x1434``. The normal-init command trace reaches
``0x1430 = 0x2c600000`` and previously stopped at that state. QEMU accepts a
64-byte-aligned target base and a zero or 16-byte-aligned stride; the bounded
frame695 qtest configures both through guest LOAD_STATE packets and checks that
its captured glyph draw changes the guest color surface and reaches END. The
test rejects an unaligned target before FE DMA completion. This does not
establish a visible original MegatronUI frame; the normal-init replay remains
the check for subsequent FE progress, and the homescreen and app-level touch
acceptance remain open.
Round 273 models the captured GC880 ``PE_LOGIC_OP`` state at ``0x14a4``.
The captured ``0xfffffc7f`` FE write preserves the operation field and clears
the single-buffer field; a qtest reads back operation COPY (``0xc``). The
bounded renderer applies the 32-bit COPY and SET logic operations to covered
color samples. Its frame695 qtest verifies the captured COPY output, a guest
SET submission writing ``0xffffffff`` to a covered pixel, an untouched pixel
outside the draw, and FE completion. The migration qtest checks register
retention. Other operation values and combinations with blending have no
captured target workload evidence. This does not establish full Qt rendering
or touch delivery.
The original firmware replay remains the check for subsequent FE progress;
the MegatronUI homescreen and application-level touch acceptance remain open.

Round 274 adds the captured GC880 depth-range state at ``0x1408`` and
normalization value at ``0x140c`` to the existing FE/render path. The original
firmware now advances past ``0x1408 = 1.0`` and ``0x140c = 0x4b7fffff``; its
next unsupported state is the piped depth address at ``0x1480``. The bounded
frame695 qtest supplies an explicit depth target and depth-test configuration,
then checks that a covered guest depth sample changes while memory beyond the
surface is unchanged and the existing color output remains within its captured
pixel tolerance. The qtest also checks FE completion, rejection of an
unsupported far value, and migration retention of depth-range/address/stride
state. The original Qt screenshot remains black with no draw packets, so this
depth slice does not claim visible UI rendering or touch delivery.

Round 275 accepts the captured GC880 ``PIPE[0].DEPTH_ADDR`` FE state at
``0x1480`` and uses a nonzero pipe-0 target for bounded depth-buffer reads and
writes, with the existing single-target ``0x1410`` path retained as a fallback
when no pipe-0 address is programmed. The qtest gives these addresses distinct,
non-overlapping guest surfaces and checks covered depth writes, untouched decoy
and outside sentinels, color output, FE completion and event IRQ acknowledgment.
The captured ``0x1480 = 0x2c895000`` address has not yet demonstrated an
original-app draw; this slice does not claim the MegatronUI home screen or
application-level touch.

Round 276 accepts the captured GC880 pipe-0 color target at ``0x1460`` and
uses it for bounded color writes when it is nonzero, retaining ``0x1430`` as
the zero-value fallback. The frame695 qtest configures ``0x1460 =
0x2c880000`` and a separate ``0x1430 = 0x2c600000`` decoy, then checks 2,498
changed pixels against the captured post-draw image (maximum RGB channel
error 2), preserved decoy/outside sentinels, bounded depth effects, and FE
completion plus event IRQ acknowledgment. The migration test retains the
pipe-color address. The earlier replay stopped at ``0x1460 = 0x2c880000``,
the captured value used by the qtest. In the latest replay, the original
firmware writes ``0x1460 = 0x2c600000`` and reaches ``0x14a4 = 0xff4fffff``
with 39 submissions, 4 completions, and no draw packets. Its QMP screenshot
remains unchanged black; this guest-memory render slice does not establish
panel scanout, the MegatronUI home screen, or touch acceptance.

Round 277 accepts the exact captured GC880 ``PE_LOGIC_OP`` masked FE write
``0xff4fffff`` at ``0x14a4``. The existing field mask preserves the COPY
operation and single-buffer state while applying the captured depth-related
field update. A focused qtest verifies the merged state, FE DMA progress into
the following event, IRQ acknowledgment, and rejection of an adjacent
unsupported value. The original firmware advances to ``0xe20 = 0x1000`` with
38 submissions, 2 completions, and no draw packets; its QMP screenshot remains
black. This does not establish visible UI rendering, scanout, or touch.

Round 278 accepts the captured GC880 rasterizer ``HDEPTH_CONTROL`` value
``0x1000`` at FE state offset ``0xe20``. The local RNND state description
identifies bits 14:12 as the compare field; this slice retains only the exact
captured word and does not claim hierarchical depth execution. A focused
qtest verifies that the FE consumes this state followed by an EVENT, raises
and clears the event IRQ, and rejects the neighboring value ``0x1001`` without
advancing the command cursor. The original firmware replay passes both captured
``0xe20`` values and next stops at ``0xa08 = 0x3f800000`` with 40 submissions,
2 completions, no draw packets and a black QMP screenshot. This does not claim
visible UI rendering, scanout, or touch.

Round 279 accepts the original firmware's GC880 ``VIEWPORT_SCALE_Z`` value
``0x3f800000`` at FE state offset ``0x0a08``, while retaining the existing
zero initialization. A focused qtest verifies readback, FE DMA completion,
the following command EVENT IRQ/acknowledgment, and rejection of adjacent
``0x3f800001``. The field is documented as a floating-point viewport scale,
but this slice does not apply a viewport transform or claim pixel effects.
The latest firmware replay advances to ``0x0a18 = 0x3f000000`` with 36
submissions, 1 completion, no draw packets, and a black QMP screenshot.

Round 280 accepts the captured GC880 ``LINE_WIDTH`` value ``0x3f000000`` at
FE state offset ``0x0a18`` while retaining zero initialization. A focused
qtest checks readback, FE command completion, EVENT IRQ acknowledgment and
rejection of adjacent ``0x3f000001``. The register file describes this value
as half a line width in pixels; this change does not add line rasterization
or claim pixel effects. The original firmware replay advances to
``0x0a38 = 0x3f000000`` with 39 submissions, 1 completion, no draw packets
and a black QMP screenshot.

Round 281 keeps the captured GC880 ``WIDE_LINE_WIDTH0 = 0x3f000000`` setup
and adds bounded resolve clear support for captured configuration
``0x20000686`` when clear mode 1 is active. A firmware replay recorded that
configuration as an unsupported state. A later replay executed a 128x20 clear
using the same captured fill and destination settings with linear config
``0x606``; the qtest combines the captured ``0x20000686`` value with those
clear parameters, verifies all output bytes and the guard region, then checks
command completion and IRQ acknowledgment. Existing resolve copy/clear tests
and GPU migration test cover the shared engine and register migration. This
does not implement tiled-source resolve, wide-line rasterization, or general
GPU output. The latest firmware replay advances from 40 to 45 submissions and
from one to three FE completions, then stops at index-buffer state
``0x644 = 0x2c88b460``; its QMP screenshot remains black, so the Qt homescreen
and scanout are still open.

Round 282 adds the GC880 four-word restore form at ``0x644`` for indexed
draws. It retains the index-buffer address and captured 16-bit index type
``1`` for nonzero addresses, retains the all-zero startup restore, and requires
the two following restore words to be zero. The
``gpu-frame695-render`` qtest expands the captured two-word index state into
this restore form, then runs the captured indexed triangle stream through the
existing bounded vertex fetch, shader, raster and guest-memory paths. It
checks 2,498 changed pixels, the color and depth decoys, framebuffer bounds,
and FE EVENT completion/IRQ. A separate qtest checks restore readback,
completion, IRQ acknowledgement and rejection of unaligned addresses,
uncaptured index types and nonzero trailing words. The final original-firmware
replay consumed the zero restore and completed five instanced draws, then
rejected a GC880 LINK header ``0x4000098d`` targeting ``0xffe3a018``.
MegatronUI remained sleeping with ``fb0``, ``galcore`` and input devices open,
and the QMP screenshot remained black. The restore and indexed draw support
do not establish the Qt homescreen, scanout or touch.

Round 283 raises the GC880 aggregate linked-prefetch bound to 8,192 units.
The captured target queue requests a 2,445-unit LINK after 2,992 prefetched
units, for a combined request of 5,437. The per-segment 4,096-unit bound and
GC320 chain bound are unchanged. The
``gpu-3d-fe-large-link-resolve`` qtest uses the captured LINK header and
prefetch size followed by a constructed bounded resolve clear; it checks all
output and guard bytes, then verifies FE END and EVENT IRQ completion. This
constructed clear is not claimed as captured target behavior. The
link-rejection qtest checks both the 4,096-unit per-segment limit and the
8,192-unit aggregate limit. An original-firmware replay passes the LINK and
completes ten instanced draws, then stops at GC880 state ``0x680`` with value
``0x2c88b0a0``. MegatronUI remains sleeping and QMP output remains black; this
does not establish the Qt homescreen, scanout or touch.

Round 284 implements the captured GC880 1024x600 supertiled-to-linear resolve
path for the recorded format, strides, channel swap and extra configuration.
The ``gpu-frame695-render`` qtest compares every resolved pixel, source and
decoy memory, and destination guards. Other tile layouts and resolve modes
remain unsupported.

Round 285 accepts the captured 16-word GC880 vertex-stream state block at
``0x680``: eight aligned stream bases followed by eight stride-only control
words. The model validates the entire block before applying any entries;
nonzero divisor and reserved control bits remain unsupported. The
``gpu-frame695-render`` test expands the two captured two-word packets into
this full block and exercises it through the indexed draw, supertiled surface
writes, tiled resolve, FE completion and EVENT IRQ. The expected ROI still has
2,498 changed pixels with maximum RGB error at most four, and source, decoy and
destination guard checks pass. A focused test checks full-block FE completion,
IRQ acknowledgment and rejection without advancing the FE cursor for a bad
divisor. The 2,047-draw stress case currently exercises vertex-span rejection;
it no longer proves the shader-budget trip point. General vertex divisors,
arbitrary stream layouts, the full Qt homescreen, scanout, touch and AC5 remain
open.

Round 292 applies the captured GC880 ``VIEWPORT_SCALE_Z`` and
``VIEWPORT_OFFSET_Z`` as IEEE floating-point values during vertex projection.
The earlier renderer interpreted ``0x0a08 = 0x3f800000`` (1.0) as 16.16,
clamped positive fragment depths to the far plane, and rejected the captured
``LESS`` depth test against fast-clear depth 1.0. The frame695 qtest now uses
the captured ``0x04011111`` depth configuration, Z scale 1.0 and offset zero;
it verifies 2,227 changed color pixels, 5,604 guest depth samples, resolve and
tile-status effects, FE completion and EVENT IRQ/ack. The original firmware
replay passes all 614,400 depth tests on its full-screen draws and shows the
background with top and bottom controls. MegatronUI remains sleeping and the
central panel remains blank; the latest replay reports 172 sleeping threads
and stops at unsupported GC880 state ``0x0a04 = 0x00368000``. This does not
establish the Qt homescreen, application-level touch or full 3D support. AC5
remains open.

Round 293 accepts the captured GC880 ``VIEWPORT_SCALE_X/Y`` pair at
``0x0a00`` as signed 16.16 values. The frame695 qtest submits the captured
``0x01b98000``/``0x00368000`` pair through the existing indexed draw path and
checks 319 changed color samples, 973 depth samples, every resolved pixel
against the rendered target, and the target's full-buffer hash, plus FE
completion and EVENT IRQ/ack. Reset clears both scales. The
original firmware replay advances past this pair and next stops at
``0x0a10 = 0x007f8000`` (the viewport Y offset); the screenshot still has a
blank central panel. This is a renderer-path capability test, not evidence
that the full Qt homescreen or touch works. AC5 remains open.

Round 294 accepts the captured GC880 ``VIEWPORT_OFFSET_X/Y`` pair at
``0x0a0c`` as signed 16.16 values ``0x00c50000``/``0x007f8000``. Its
preceding firmware packet sets ``VIEWPORT_SCALE_X/Y`` to the same pair. The
frame695 test submits both captured packets through the indexed draw, checks
5,490 changed color words and 845 depth samples, verifies
full-buffer surface/depth hashes and every resolved pixel, then checks FE
completion, EVENT IRQ/ack, reset and migration. The firmware replay advances
to unsupported state ``0x0a80 = 0x3829d53c``. Its screen still shows the
background and controls around a blank center; the Qt homescreen and touch
remain unverified. AC5 stays open.

Round 295 accepts the three captured GC880 ``PA_ZERO_SETUP_6`` values at
``0x0a80`` (``0x38801003``, ``0x3829d53c`` and ``0x38089113``) seen with
viewport widths 1024, 679 and 546. The reverse-engineered register description
identifies the value as width-dependent but does not establish its independent
raster effect. The frame695 qtest submits each captured value before the
indexed draw and checks the existing color/depth hashes, resolve, FE cursor,
END and EVENT IRQ/ack; migration and reset are covered. The original firmware
passes ``0x38089113`` and reaches the next viewport-derived value
``0x38669cd5`` (width 922). It has 97 queue submissions, five completions and
164 instanced draws, but the central panel remains blank. This only establishes
captured state acceptance and the tested draw path; the full Qt homescreen,
scanout and touch remain open. AC5 stays open.

Round 296 applies the captured GC880 scissor rectangle at ``0x0c00`` and
accepts its paired viewport clip limits at ``0x0c20`` in the existing indexed-
triangle path. Bounds are interpreted as nonnegative 16.16 screen coordinates,
limited to the renderer's 4096-pixel extent; the captured ``0x45000000``
scissor sentinel remains accepted for an unbounded edge. The renderer currently
uses pixel centers for fractional edges, but the captured traces do not
establish the GC880's fractional edge rule; treat that convention as an
unverified implementation hypothesis. Five frame695 qtest variants submit
scissor and clip values. One matches the 1024x600 packet in the retained
firmware trace; the 394x254, 394x600, 679x600 and 922x600 cases are additional
range-stress inputs, not claims that those values were captured from the
device. The tests compare color and depth memory, check resolved output and
guard regions, and cover completion, reset and migration.
These tests establish the model's scissor output; the paired viewport clip
registers are read back, but their independent raster effect is not verified.
The original firmware replay passes the captured packets and reaches the
subsequent unsupported ``0x0a80 = 0x37ea1d45`` state with 79 queue submissions,
three completions and 101 instanced draws. The Qt homescreen and touch remain
unverified; this does not establish complete screen rendering. AC5 stays open.

Round 297 extends the existing bounded GC880 renderer to consume a
four-vertex ``DRAW_INSTANCED`` triangle-fan packet (mode 6, one instance,
zero start index), using the existing vertex fetch, shader subset, raster,
color write and FE completion paths. The frame695 qtest reuses its captured
state and input data, changing the draw topology to exercise the fan path. It
uses captured ``COLOR_FORMAT=0x06100f10`` and ``PA_ZERO_SETUP_6`` values
``0x38801003``/``0x37f49e96`` with the reset depth configuration. The first
Round297 replay stopped at ``0x0a80=0x37f49e96``; after accepting that exact
captured value, the replay reaches five indexed 60-vertex draws and advances
to unsupported pixel-shader uniform state ``0x7000=0x3f7f667a``.
The focused qtest submits this state with a four-vertex fan, observes 5,180
changed guest color words, verifies the decoy and guard memory, and checks
EVENT IRQ acknowledgement and FE completion. This packet test demonstrates
QEMU memory effects; the original firmware replay is a separate integration
check and continues to use indexed triangles. MegatronUI remains alive at the
serial marker, but this replay has no screenshot proving a visible home screen.
Fan output on the physical GC880, full shader ISA, full Qt rendering, scanout
parity, touch and AC5 remain open.

Round 298 generalizes one-word FE scalar writes across the captured GC880
pixel-shader uniform bank at ``0x7000``–``0x7fff``. The vendor driver places
fragment uniforms at ``0x7000``; the model stores them in the existing GC880
context array, which is reset and migrated with the GPU. The frame695 qtest
loads a four-component uniform vector, applies captured scalar ``0x3f7f667a``
to its first component, and uses a synthetic pixel-shader MOV to write
``0xfffe8040`` to 5,604 newly changed guest pixels. It checks FE completion,
EVENT IRQ acknowledgement, guard memory and reset-visible state. The shader
program and remaining vector components are test inputs, not captured firmware
state. The existing migration qtest loads this scalar before migration, but
does not yet prove it with a post-migration draw. The headless firmware run
reached the MegatronUI startup message. QEMU did not exit within the QMP and
SIGTERM shutdown timeouts and was killed; no screenshot was captured, so this
does not establish that the Qt homescreen rendered. Physical pixel parity,
complete shader behavior, touch and AC5 remain open.

Round 299 accepts the captured GC880 ``PA_ZERO_SETUP_6`` values as the
width-derived viewport parameter described by the Vivante register reference,
bounded to finite integral viewport widths from 1 through 1024. It also accepts
the captured color-target format ``0x06010f10`` alongside the previously
used supertiled format. The frame695 qtest submits the complete vertex, shader,
texture and draw sequence with that target format, verifies the changed guest
surface against the captured center reference, resolves the tiled surface to
guest memory, checks every output pixel and guard bytes, and observes FE
completion with EVENT IRQ acknowledgement. A rejected out-of-range viewport
sample leaves FE state and IRQ unchanged. The original firmware diagnostic boot
reaches the ``MegatronUI`` launch marker without a GPU guest-error diagnostic;
this headless run does not establish that the Qt home screen rendered. The
physical device could not be queried during this round, and the synthetic
frame695 replay is not a full capture of that firmware frame. Full shader and
surface coverage, displayed home-screen parity, touch and AC5 remain open.
Round 361 corrects the former layout classification: with
``PE_COLOR_FORMAT.SUPER_TILED`` clear, GC880 render-target pixels use the normal
4x4 tiled layout, not linear rows.

Round 300 accepts the captured GC880 ``DEPTH_CONFIG=0x01010710`` state. Its
depth mode is ``NONE`` and ``DISABLE_ZS`` is set, so the renderer completes the
color draw without reading or writing the configured depth surface. The
``gpu-frame695-tiled-color-depth-disabled-render`` qtest replays the captured
frame's shader, texture, vertex and indexed-draw inputs with this depth state
and the captured 4x4 tiled color target. It verifies changed color pixels, an
unchanged depth surface, the resolved output pixels, FE completion and EVENT
IRQ acknowledgement. The original-firmware trace now passes this state; later
firmware commands may still stop on unsupported GC880 behavior, and home-screen
rendering and touch remain unverified. Other depth configurations remain
outside the model's bounded subset; their rejection here does not claim that
the physical GC880 rejects them.

Round 301 also consumes the captured ``HDEPTH_CONTROL=0x7000`` word at FE
state offset ``0x0e20``. The new
``gpu-frame695-captured-hdepth-tiled-color`` qtest includes this word in the
frame695-derived indexed draw with the depth-disabled color configuration. It
verifies the captured state readback, pixel output, unchanged depth memory,
resolve and FE EVENT completion/IRQ. The register XML identifies the compare
field, but the available evidence does not establish hierarchical-Z memory or
acceleration effects; none are claimed. Other ``0x0e20`` values remain outside
the bounded model: QEMU accepts only the captured values ``0``, ``0x1000`` and
``0x7000``. Rejection of other values is a model policy, not a claim about
silicon validity.

Round 302 corrects the GC880 PA state at ``0x0a34`` from an incorrectly named
placeholder to ``PA.CONFIG`` and accepts the target capture ``0x20412000``.
The documented fields select solid fill, smooth shading and wide-line mode;
the captured bit 29 is retained without assigning it semantics. The renderer
uses the fill-mode field to select its implemented solid triangle path; other
fill modes remain outside this subset. The
``gpu-frame695-captured-pa-config`` qtest substitutes this PA state in all six
captured setup packets, replays the frame695 indexed draw, and verifies changed
guest surface memory, the linear resolve, FE completion and EVENT IRQ. The
state test rejects a one-bit-corrupted value, and the migration test preserves
the captured state. The meaning of bit 29, other fill modes, full GPU behavior,
and a Qt homescreen remain open.

Round 303 accepts the captured GC880 vertex-shader ``INPUT_COUNT=0x102`` and
uses its documented low four count bits as two active vertex inputs. The
reserved bits are retained but are not interpreted. The
``gpu-frame695-captured-vs-input-count`` qtest substitutes this captured state
in the six setup packets and verifies that the frame695 draw still changes
guest surface memory, resolves the expected pixels, and reaches FE completion
and EVENT IRQ. Reset, invalid-neighbor rejection and migration are covered.
Other input-count encodings remain outside this bounded subset.

Round 304 applies the GC880 vertex and pixel ``TEMP_REGISTER_CONTROL.NUM_TEMPS``
values to the existing shader interpreter. The frame695 fixture's vertex
shader writes temporary register 3 and its captured allocation is 4; it stays
the successful reference for surface output, resolve, FE completion and EVENT
IRQ. The test also replays the same command with vertex allocation 2 and checks
that the out-of-range temporary use is rejected before render work. The command
separately materializes its color-clear state, which may change the surface
even when the draw is rejected. This fixture is not the target's shader. The
actual firmware writes
``0x080c = 2`` after its two-input state; the diagnostic replay determines
whether its following shader setup advances. The pixel shader's captured
allocation is 2 and continues through the color path. Only temporary-register
accesses within the implemented GC880 shader subset are modeled; other shader
instructions and complete pipeline behavior remain unsupported.

Round 305 accepts the captured GC880 ``GL_VERTEX_ELEMENT_CONFIG`` value
``0x11`` at ``0x3814`` and uses its vertex-reuse bit for triangle-fan anchor
reuse. The frame695-derived qtest submits that state before a four-vertex fan,
checks 5,180 changed guest-surface words, preserves the decoy surface, observes
two anchor reuse hits with no anchor refetches, and verifies FE completion and
EVENT IRQ acknowledgement. The state test accepts ``0x1`` and ``0x11`` and
rejects ``0x3``, ``0x10`` and ``0x31`` before FE progress; migration preserves
``0x11``. In a headless original-firmware replay the captured state is followed
by a four-vertex fan draw and the trace records two anchor reuse hits. The run
then reaches the next unsupported state at ``0x1604 = 0x686``. Other reuse
modes and indexed triangle fans remain unsupported and are rejected before
rendering. Full GC880 behavior, visible Qt output and touch remain open.

Round 306 models the captured GC880 ``RS_CONFIG=0x686`` 4x4 tiled
A8R8G8B8-to-linear resolve. The bounded captured geometries are 704x152,
544x180, and 704x180; the resolver snapshots source tiles before writing the
linear destination and preserves row padding. The qtest checks every output
pixel, unchanged source, destination guards, FE completion and EVENT IRQ, plus
an unsupported stride rejection. GPU migration retains ``0x1604=0x686``.
The original firmware replay executes two ``0x686`` configurations and
continues into the later context stream before stopping at a different
unsupported ``LOAD_STATE`` at ``0x600``. This does not establish a visible Qt
home screen or physical pixel parity. Other resolve layouts and full GC880
behavior remain unsupported.

Round 307 accepts the captured four-entry GC880 FE vertex element block at
``0x600``. It validates all four element formats and byte ranges, then the
existing vertex fetch path executes a frame695-derived indexed draw. The qtest
checks the resolved guest surface, guards, FE completion and EVENT IRQ, rejects
an invalid element, and checks reset and migration. Its draw-input trace records
three active inputs; the exact four-word block is separately checked by the
state and migration tests. The original firmware writes ``VS.INPUT_COUNT`` as
``0x103`` before the four-entry block, so only three entries are active in that
captured state. Firmware then reaches the next unsupported vertex input route
``0x820 = 0x03010200``. This headless progression does not prove a visible Qt
home screen or pixel parity. Other layouts, route encodings and full GC880
behavior remain open.

Round 316 implements the GC880 color and Z fragment-cache writeback behavior
used by the captured ``0x380c`` flush masks. The bounded renderer keeps 16
64-byte lines per cache, observes its own cached color/depth values, and writes
dirty victims back when replacement requires space. ``0x380c`` bit 1 flushes
color, bit 0 flushes Z, and bit 2 invalidates texture lines. Its qtest redirects
the frame695-derived draw to isolated guest surfaces and checks pending writes,
color-only and Z-only flushes, FE/EVENT completion and IRQ. It resets with
pending lines and checks RAM is unchanged by reset, then migrates another set
of pending lines and verifies a destination-side ``0x380c=3`` flush publishes
both surfaces. The replacement order is a deterministic implementation choice;
the target cache policy is not established. The manual's fragment-cache table
contains conflicting Z-line counts; the dedicated Z/stencil table says 16 and
is used here. CPU-write snooping and fast-clear tile-status interaction remain
unsupported, along with full GC880 behavior, physical pixel parity, the visible
Qt homescreen and touch. AC5 remains open.

Round 317 accepts the captured GC880 context value ``0x3838 = 0x48000000``.
The Round313 firmware trace stopped at this value, and the public etnaviv state
database still labels the register undocumented. QEMU retains the accepted
state without assigning it meaning. A frame695-derived qtest changes a captured
``0x3838 = 0x80000000`` context write to ``0x48000000``, then checks the
following indexed render's guest-memory result and FE/EVENT completion. A
separate original-firmware replay continued through repeated 108-index textured
draws to ``MegatronUI``; that trace does not contain a ``0x48000000`` write.
Its QMP capture shows status and footer controls with an incomplete central
loading view. It does not show the Qt homescreen or establish physical pixel
parity. The meaning of ``0x3838`` and exact UI text rendering remain open, as do
touch consumption, the rest of GC880 and AC5.

Round 319 accepts single-word GC880 ``LOAD_STATE`` writes to the eight
``VERTEX_STREAMS`` base slots at ``0x680`` through ``0x69c`` and their eight
control slots at ``0x6a0`` through ``0x6bc``. This matches the Etnaviv state
database's stream register layout and the original firmware's one-word update
at ``0x680=0x2c88abc8``. Base values must be four-byte aligned; the modeled
control values retain only a nonzero low-byte stride, with divisor and other
bits remaining unsupported. The frame695-derived qtest replaces its two packed
base/control writes with four single-word writes, then runs the indexed draw
and resolve. It checks the resulting guest surface, untouched guards, FE
completion and EVENT IRQ. Focused state tests check reset, valid individual
base/stride updates, and malformed alignment or reserved bits. The same stream
state uses the existing migrated GC880 context array. An original-firmware
replay with this update passes the prior ``0x680`` stop and QMP captures the
complete Qt home screen after 240 instanced draws. This confirms visible output
from the emulated workload, not physical pixel parity. The later trace still
stops on unsupported state ``0x3824=0x2d1a8200``. A QMP tap on the visible My
Entry Panels icon produces the complete ST1633I press/release reports and IRQ
transitions, but the before/after screenshots are identical; application
navigation is not verified. Full GC880 behavior, verified application touch
response and AC5 remain open.

Round 320 implements one bounded GC880 occlusion-query interval. A one-word
``LOAD_STATE`` write to ``0x3824`` starts the interval at a nonzero, 8-byte
aligned GPU address. Each successfully rendered supported draw contributes its
depth-test-passing samples (or its completed color fragments when depth testing
is disabled). A write to ``0x3830`` ends the interval and stores the accumulated
64-bit little-endian result through the GC880 address translation path. The
frame695-derived qtest keeps a sentinel in the result slot while the captured
depth-tested draws execute, then checks the nonzero result, surrounding guards
and FE completion after the control write. It also checks that reset cancels
the interval and that an active interval survives migration. The available
state database and Mesa code do not establish predicate behavior, multiple
query slots, stencil accounting or results for unsupported draw paths; these
remain outside this model. Full GC880 behavior and AC5 remain open.

The GC320 FE accepts the captured tile-status cache flush at ``0x1650 = 1``
as a no-op because this model has no tile-status cache. The original firmware
also loads ``0x3808 = 0x701`` into the GC320 FE stream and follows it with the
FE-to-PE STALL token ``0x705``. QEMU retains the semaphore state and accepts
only this captured STALL header/token pair when the matching ``0x701`` state
is present. The qtest verifies that this setup reaches the following event IRQ
and that a mismatched STALL token does not complete the queue.
The GC320 path does not execute shaders. Original Qt rendering and the
homescreen remain unverified.
Framebuffer scanout now presents the captured startup splash. EGLFS rendering
and full 3D acceleration remain separate open goals.
Round 230 adds bounded GC320 PE1.0 ``LINE`` drawing for solid X8R8G8B8 and
A8R8G8B8 colors. Rounds 236–238 add R5G6B5, A4R4G4B4 and A1R5G5B5 output
using foreground-color conversions already tested by the CLEAR path. The FE
``DRAW_2D`` packet supplies start and end coordinates; the model applies
integer Bresenham stepping, omits the end point, clips each pixel against the
programmed rectangle, and writes each resulting color to guest RAM. This subset
accepts only the solid-pattern ROP2 copy configuration. Other formats,
patterned lines, ROP4, blending and rotated/tiled surfaces remain unsupported.
Focused qtests cover 32-bit and R5G6B5, A4R4G4B4 and A1R5G5B5 LINE formats.
They check exact pixels, clipping, endpoint exclusion, A1 alpha packing, FE
completion, and YUY2 rejection before any write. These tests do not establish
that the captured Linux driver submits LINE commands. Visible output, full 3D
acceleration and AC5 remain open.
Round 231 adds PE2.0 source color-key transparency to the bounded 32-bit
X8R8G8B8/A8R8G8B8 ``BIT_BLT`` path. The ``PE_TRANSPARENCY`` source selector
uses KEY mode with an equal low/high
source color range. A matching packed source pixel leaves the destination
unchanged, while other pixels copy through the existing clipped path. The
qtest checks mixed keyed/non-keyed pixels, clipped edges, FE completion, reset,
migration of the selector/key bounds, rejection of R5G6B5 key mode, and rejection
of unequal key bounds before writes. The reference describes the range and
selector, but no target Linux color-key command
stream has been captured; other formats and transparency modes remain open.
Round 232 adds PE2.0 destination KEY transparency to this bounded 32-bit
``BIT_BLT`` path. ``PE_TRANSPARENCY`` destination KEY is accepted only when
``DEST_COLOR_KEY`` and ``DEST_COLOR_KEY_HIGH`` contain the same packed word.
Pixels whose existing destination word matches the key are copied from the
source; nonmatching destination pixels and pixels outside clipping stay
unchanged. Round 234 permits source and destination KEY together: a pixel is
written only when its source is outside the source range and its old
destination is inside the destination range. Pixels failing either condition
remain unchanged. This composes the separately documented transparency modes
and independently configurable PE2.0 selectors; a target Linux combined-key
workload is not available. The captured GC320 revision 0x5007 maps to PE2.0 in
the Etnaviv compatibility database. The QEMU probe advertises only the 2DPE20
capability bit; the target feature register was not read, and no visible output
is claimed.
Round 233 extends both bounded PE2.0 key paths to inclusive low/high ranges.
Source pixels inside the range are transparent; destination pixels inside the
range are eligible for replacement. Equal bounds retain exact-key behavior,
while reversed bounds are rejected before memory effects. The implementation
compares packed 32-bit words as unsigned numeric values; component-wise color
comparison and other formats are not claimed. Focused qtests cover both
endpoints, values immediately outside the range, clipping, FE completion and
reversed-bound rejection. The manual and captured HAL support ranges, but no
target Linux range-key command stream, visible output, or full 3D work is
claimed.
Round 234 allows both KEY selectors in the same bounded BIT_BLT. Its focused
qtest exercises the four source/destination in-range combinations, clipping,
FE completion, and no-effect rejection for either reversed range. This is the
documented mode composition implemented in QEMU; it is not evidence that the
target submitted a combined-key command.
Round 323 adds a bounded GC320 ``STRETCH_BLT`` source-copy path for linear
A8R8G8B8 surfaces with exact integer 15.0 source steps, represented by
whole-pixel values in the 15.16 stretch-factor registers. It applies the
per-rectangle source origin, destination clipping, and step to select source
pixels, checks source-row and 32-bit address bounds before reading pixels, and
buffers the selected source pixels before destination writeback. Fractional
factors, filtering, rotation, tiling, transparency, and other formats remain
unsupported. The deterministic fixture adapts Etnaviv's
``attic/test2d/stretchblt2d.c`` register and packet sequence: it samples a
16x16 surface at a step of three into a clipped 6x6 destination rectangle and
checks every pixel and guard in an 8x8 output. It then verifies EVENT IRQ and
FE completion, retained framebuffer contents across reset, and no-write/no-IRQ
rejection for fractional factors and an out-of-stride source span. The fixture
is self-contained and does not require Etnaviv or firmware at test time. This
is source-derived protocol evidence; the available board uses the vendor
``galcore`` driver, so no physical Etnaviv command capture or target
``STRETCH_BLT`` submission is claimed. Round 324 adds a bounded GC320
horizontal ``HOR_FILTER_BLT`` pass for linear A8R8G8B8 surfaces. It uses the
15.16 horizontal factor, source and target windows, and stored phases 0–16 of
the nine-tap 1.14 coefficient table. The synchronous pass checks every source tap before
writing destination pixels, then signals completion through FE EVENT 5. Its
deterministic Etnaviv-derived fixture compares every output pixel and guard
byte for a phase-8 asymmetric kernel, checks FE completion and IRQ
acknowledgement, migrates and reuses the programmed coefficient table, retains
framebuffer contents across reset, and rejects a source window too small for
the taps before output or event completion. Round 325 adds a bounded vertical
``VER_FILTER_BLT`` pass using the 15.16 vertical factor, VR source and target
windows, and the same stored phases 0–16. Its deterministic Etnaviv-derived
fixture checks every output pixel and guard for an asymmetric phase-8 kernel,
FE completion and EVENT 5 acknowledgement, kernel-table migration and reuse,
reset retention, and no-write/no-IRQ rejection for an out-of-window tap span
and a non-unity horizontal factor. Mirrored phases 17–31 were unsupported at
that round and are added in Round 332 below. One-pass filtering, other formats,
tiling, rotation,
blending, asynchronous execution,
and XTS proprietary stream compatibility remain unsupported. These are
source-derived protocol fixtures; they do not demonstrate that the target
submitted these filter commands. Full GC320 behavior and AC5 remain open.
Round 326 adds bounded YV12 4:2:0 source input to the horizontal filter, with
Y/V/U planes, subsampled chroma and the reference manual's limited-range BT.601
conversion to A8R8G8B8 before the filter kernel. Its fixture checks complete
guarded output, FE completion/EVENT 5, kernel-table migration/reuse, reset
retention, and pre-effect rejection for a wrapping V-plane address and
unsupported color-control bits. Round 327 adds the reference manual's
limited-range BT.709 equations, selected by PE_CONTROL bit 0; its deterministic
fixture checks a second complete guarded output, FE completion/EVENT 5, and
rejects unsupported PE_CONTROL bits before effects. These are source-derived
format tests, not XTS7 captures. Other planar/packed YUV formats and YUV output
remain unsupported. The fixture maps YV12 planes according to the named
UPLANE and VPLANE registers plus the Linux format order. The Etnaviv example
appears to assign those addresses in the reverse order, so its plane writes do
not validate the fixture's mapping; no physical XTS7 submission has been
captured.
Round 328 adds packed YUY2 4:2:2 input (``Y0 Cb Y1 Cr``) to the same horizontal
filter, with shared chroma per pixel pair and both limited-range BT.601 and
BT.709 conversion. Its deterministic fixture checks complete guarded output
for each color space, FE completion/EVENT 5, migrated selector and kernel,
reset retention, and pre-effect rejection for source-address wrap and
unsupported control bits. This is source-derived format coverage, not an XTS7
capture; proprietary driver compatibility and physical pixel parity remain
unverified. Other planar formats and YUV output remain unsupported.
Round 329 adds packed UYVY 4:2:2 input (``Cb Y0 Cr Y1``) alongside YUY2 in the
horizontal filter. The format-specific fixture checks BT.601/BT.709 output,
guards, FE completion/EVENT 5, migration of color selector and kernel, reset
retention, and pre-effect rejection for source-address wrap and unsupported
control bits. This is source-derived Etnaviv-format coverage, not an XTS7
capture; proprietary-driver compatibility and physical pixel parity remain
unverified.
The captured SDL clock driver declares the
GPU2D selector's parents as AXI, PLL3 USB OTG, PLL2 PFD0 and PLL2 PFD2, then
requests PLL2 PFD1 during initialization; the request returns ``-EINVAL``.
A read-only target clock summary shows the selector on PFD0, the GPU2D gate
parented to the GPU3D shader clock, and GPU2D/AXI gates disabled. It reports
528 MHz for the GPU3D core, shader, and GPU2D gate parent. QEMU publishes that
captured effective core rate while each CCGR1 gate is enabled and stops the
output while the gate is closed. Round 221 implements the i.MX6Solo CBCMR
GPU2D and GPU3D selector and plus-one divider fields and derives the clocks from
the selected PLL/PFD route, including AXI and MMDC CH0 AXI parents. The physical
SOM marking identifies i.MX6Solo, so these fields follow the Solo reference
manual despite the captured ``i.MX6DL`` Linux family ID and the matching kernel
clock driver's DualLite-specific GPU2D selector at bits 17:16. The two views
remain an integration risk: this model keeps the captured family identity, but
models the physical Solo register map. Qtests cover all four encoded parents
for both cores, dividers, PLL2 powerdown/bypass, PLL3 reset bypass, PFD changes,
gate interaction, front-end stall/resume, and route migration. This does not
establish that the captured Linux driver programs the Solo map or successfully
submits GPU work.
Further graphics command coverage, general surface translation, GPU interrupt
causes and full 3D acceleration remain open. Bounded IPU framebuffer scanout
is implemented as described above.

The captured DTB is preserved with ``fsl,imx6dl`` and CPU0/CPU1 nodes. Captured
and live Linux evidence report CPU1 failed/offline and only CPU0 active; the
one-CPU machine does not infer active CPU count from DT node presence.

Machine properties
------------------

The default and maximum are one CPU and 512 MiB of RAM. The machine rejects
RAM sizes above 512 MiB. RAM begins at ``0x10000000``. The
``floorcall-pressed`` and ``alarminput-pressed`` properties default to
``off`` (released); setting either to ``on`` asserts its active-low GPIO input.
They can also be changed at runtime with QMP ``qom-set`` on ``/machine``.
For example, start with the floor-call key held using
``-machine came-xts7,floorcall-pressed=on``.
Set the optional ``eeprom-drive`` property at machine startup to name a QEMU
block backend with at least 128 bytes. When supplied, the existing AT24 model
loads and saves its 128-byte image through that backend; the rest of a larger
backend is unused. For this storage property, QOM changes after machine
initialization are rejected.
Without it, the machine keeps using the captured image embedded in the board
source.

To start from the captured image and keep later guest writes in a raw file:

::

   python3 -c 'from pathlib import Path; seed = bytes.fromhex( \
       "01 00 13 ff 4c 00 61 dd 17 09 1a"); Path("xts7-eeprom.raw").write_bytes( \
       seed + b"\xff" * (128 - len(seed)))'
   qemu-system-arm \
       -drive if=none,id=xts7-eeprom,file=xts7-eeprom.raw,format=raw \
       -machine came-xts7,eeprom-drive=xts7-eeprom \
       -kernel /path/to/zImage -dtb /path/to/came-xts7.dtb -m 512M -smp 1 \
       -append "console=ttymxc3,115200 root=/dev/mmcblk2p2 rootwait" \
       -drive file=/path/to/emmc.img,if=sd,index=2,format=raw \
       -display none -monitor none \
       -serial null -serial null -serial null -serial stdio

The ST1633I child exposes QOM properties ``touch-active``, ``touch-x`` and
``touch-y`` for one host-injected contact, matching the target's captured
``MAX_NUM_TOUCHES=1`` setting; coordinates are clamped to the captured 1024 by
600 panel. The ST1633i chip supports up to five contacts, but QEMU does not add
those slots to this Came target model. QEMU pointer input also reaches the
same report path: absolute X/Y values map to panel coordinates and the left
button controls contact. A complete five-byte report read releases the
active-low IRQ; each new contact sample reasserts it. Pending report state and
IRQ level are migration-tested.

The shared SoC maps its ROM window, but this machine does not provide a
firmware image or board flash contents for a ROM boot flow. The ARM Linux
loader uses the kernel image's entry information; no board-specific kernel
load address is imposed.

Known limitations
-----------------

* IPUv3H has stored ``IPU_CONF``, ``IPU_DISP_GEN`` and ``IPU_MEM_RST`` register
  subsets plus DC map configuration words ``0..26`` and register-0 words for
  UGDE events 0 and 1, and accepts
  a modeled IPU1 DI0 input clock. DI0 base clock-generator words 0 and 1 and
  ``DI0_GENERAL`` and ``DI0_POL`` also store their documented fields without
  controlling a modeled pixel clock, synchronization signal or pin.
  ``DI0_SYNC_AS_GEN`` stores the driver-used sync-assistance controls, but
  does not generate a sync signal or establish panel timing. ``DI0_DW_GEN_0``
  stores its documented data-wave control word, but selectors do not execute
  or drive a pin. ``DI0_SW_GEN0_1``/``DI0_SW_GEN1_1``,
  ``DI0_SW_GEN0_2``/``DI0_SW_GEN1_2``, ``DI0_SW_GEN0_3..9``/
  ``DI0_SW_GEN1_3..9`` and ``DI0_STP_REP_1`` through
  ``DI0_STP_REP_4`` and ``DI0_STP_REP_9`` store
  manual-defined sync-generator configuration and repeat fields only; counters
  do not advance and no waveform is produced. Other step-repeat words remain
  unimplemented.
  ``DI0_SCR_CONF`` stores its documented screen-height field, but VSYNC
  calculation and anti-tearing behavior remain unsupported.
  IPUv3H CPMEM provides sparse storage for 160 rows of five 32-bit words with
  a 32-byte row stride. Reserved padding remains unimplemented; reset enable
  bit 2 clears the stored parameter words. CPMEM does not execute channel
  parameters. DMFC write-channel/display-processor-channel configuration,
  their definition words and GENERAL1/GENERAL2/IC_CTRL fields store CPU-visible
  configuration only; FIFO allocation, arbitration, IDMAC requests and
  transfers remain unsupported. The DMFC read-channel, status and alternate
  registers remain unimplemented. CSI1 CPD control and selected compander
  constants store documented fields at the Linux-mapped address; active target
  use remains unresolved. Processing and camera capture remain unsupported.
  CSI0 sensor configuration, sensor/actual frame sizes, output-frame control
  and CCIR code 1 store the captured driver's manual-defined setup fields.
  CSI0 force-EOF self-clears and logs as unimplemented because the model has
  no frame-event producer. Sensor input, decimation effects, CSI/SMFC/IDMAC
  transfers, frame status/interrupts and camera pixels remain unsupported.
  IPU interrupt-enable words ``IPU_INT_CTRL_1..15`` store documented
  writable bits only; CTRL9 bits 28:26 follow the stored-enable behavior seen
  in the captured Linux driver and live target readback. The manual's separate
  write-one-to-clear wording remains unverified. The 15 manual-defined W1C
  ``IPU_INT_STAT`` words are mapped with zero reset. Rounds242–243 add the
  channel-23 NFACK and BG_SYNC_EOF event producers at the modeled frame
  boundary, with interrupt-enable-gated sync IRQ; other event producers and
  other IPU GIC interrupt causes remain unimplemented. IPU registers beyond
  these subsets, DMA,
  IDMAC behavior beyond channel-23 scanout, DC/DI timing, other interrupt
  causes, and LVDS output are not modeled. Channel-23 RGB32 scanout is described
  in the IPU display section above.
  The current diagnostic logs an ``ipu_task_thread`` NULL-pointer Oops after
  DMFC normal-mode setup; the current Unit111 dmesg probe has no matching Oops
  line. Its cause and the difference from hardware remain unresolved.
  DC map words
  store configuration fields only and do not perform pixel mapping. UGDE words
  store controls only; event
  counters, triggers, priority arbitration and DC microcode remain unsupported.
* IOMUXC GPR support includes GPR0/GPR1 storage, GPR2 LDB-control and GPR3
  LVDS-source selectors, SD4_DAT1 mux ``0x344`` and pad-control state
  ``0x72c``, and the captured AUDMUX4 DISP0_DATA20..23 mux, pad-control and
  daisy-select words, plus the active I2C3 ``i2c3grp-4`` mux, pad-control and
  SCL/SDA input-daisy words. Active UART3 ``uart3grp-2`` and UART4
  ``uart4grp-1`` mux, pad-control and RX daisy-select words are also stored.
  The three active ``hoggrp`` GPIO_2, EIM_D19 and GPIO_4 mux/pad pairs are
  stored as well.
  These are register-storage subsets; pad electrical effects, UART signal
  routing, AUDMUX/SSI audio flow and I2C/touch signaling remain unsupported.
  The CCM models
  the selected PLL2 PFD to the LDB DI0 serializer root and divided IPU1 DI0
  clock route, including its divider and gates. The target root is 352 MHz and
  IPU1 DI0 is 50,285,714 Hz. PWM3 is logically routed to SD4_DAT1 for ALT2;
  SD4_DATA1 and GPIO2_IO09 endpoints, analog pad effects, other mux groups and
  pad-control registers, other LDB input routes,
  LVDS bit serialization/electrical behavior and IPU pixel processing are not
  modeled. The stored route and clocks do not drive pixels or produce display
  output.
* PWM1–4 have a partial control/status/FIFO/event model and receive the CCM-gated
  ``ipg_clk_highfreq`` input. The captured target enables PWM3 at 66 MHz.
  ``PWMCNR`` advances and wraps for the captured IPG_HIGH source using the
  programmed prescaler and period. FIFO samples advance at rollover with the
  configured repeat count; compare, rollover and downward FIFO-watermark
  crossings latch status and feed the independent FIE/RIE/CIE gates. The
  fourth-preload guidance conflict remains unresolved. The other PWM clock
  sources, low-power/debug behavior, pad electrical behavior and visible
  backlight/display output are not modeled. The internal ``pwm-out`` signal is
  connected to the logical SD4_DAT1 mux output only for ALT2; no electrical pin
  or rendered light is modeled. Other active
  windows without SoC models remain visible through ``unimplemented-device``
  handlers.
* The CSR UniFi model does not run firmware, implement HIP/shared buffers,
  generate firmware-specific interrupt causes, move WLAN packets, or provide
  Wi-Fi networking. Generic SDIO pending-function, DAT1, SDHCI ``CARD_INT``
  and USDHC2/GIC delivery are modeled, but 4-bit interrupt-period timing and
  other pin-level clock behavior are not.
* The PCF8563 CLKOUT QEMU clock carries frequency only; waveform phase/duty and
  physical open-drain/high-impedance pin behavior are not modeled. The board
  does not connect this output, and the captured Linux driver does not
  configure it. Low-voltage detection and INT electrical behavior are also
  unmodeled; the board interrupt destination is unknown. Alarm and countdown
  behavior are generic datasheet-based support and are not used by the driver.
* SNVS secure IRQ SPI 20, LPWUI wake/power effects, periodic alarm,
  glitch-detection behavior, unexplained LPSR bit 30, silicon reset values and
  other SNVS control/status functions are not modeled.
* By default the AT24C01 starts with the captured 128-byte image and guest
  writes are lost when QEMU exits. Supplying ``eeprom-drive`` makes the first
  128 bytes persistent through the block backend. Page writes wrap inside the
  configured 16-byte page. The Came model applies a 5 ms internal busy profile
  after STOP and NACKs both read and write addresses during that interval.
  This is based on the compatible ST M24C01 family's specified maximum; the
  exact fitted vendor and physical cycle time remain unknown. EEPROM state is
  migration-tested for the image, address cursor and remaining busy interval
  at a completed I2C transaction boundary. External backing-store consistency,
  aborted page-program behavior, power-loss programming and endurance remain
  outside the model.
* The ADV7280 control interface and captured GPIO pins are partial. STATUS1
  has no documented reset value and starts at zero by emulator policy. Its
  ``IN_LOCK`` and ``FSC_LOCK`` bits use host QOM stimuli; unlock sets
  ``LOST_LOCK`` until STATUS1 is read. The Interrupt/VDP map implements only
  lock/unlock status, mask and clear, with the documented logical INTRQ
  polarity and pulse/level timing. The GPIO abstraction cannot represent
  open-drain impedance; it uses a high inactive level. Analog lock detection,
  other interrupt causes, VST semantics, BT.656 output and IPU capture remain
  unmodeled. The captured kernel export has no successful ADV probe line. The
  board display path is also unmodeled. The ST1633I follows the target's
  reported one-contact configuration; alternate panel/firmware contact counts,
  capacitive sensing, scan timing and gestures are not modeled. GPIO4_14 reset
  requires the 1 us low pulse documented by the ST1633i datasheet.
  The SGTL5000 I2C control interface and SSI1 are partial, as is the ASRC Linux
  initialization register subset. SSI1 models the captured probe controls and
  bounded TX FIFO0 storage/occupancy with a host shift stimulus, RX0/RX1
  decoded-word FIFO/status, and receive/transmit IRQ and named DMA-request
  paths. FIFO1 TX remains occupancy/status-only. TDMAE projects the
  selected status from either TX FIFO onto the legacy-named ``tx0-dma-req``;
  RDMAE projects selected RX status onto
  ``rx0-dma-req``. Captured ``dmas`` maps RX0 to event 37 and TX0
  to event 38; ``fsl,ssi-dma-events`` is ordered TX0,RX0. The request outputs
  are delivered to the matching SDMA event inputs. The captured CHNENBL mapping
  sets the selected channel bits in guest-visible EVTPEND, and EVT_MIRROR2
  reports events 37/38 until read. SDMA channel scheduling and transfers remain
  unmodeled. Read-only checks on the target
  show SSI1 RX event 37 enabled
  for SDMA channel 2 and TX event 38 for channel 1, both with nonzero priority,
  while playback and capture are active and FIFO0 counts vary. The SDMA IRQ
  also advances. Linux sysfs reports SDMA DMAengine IDs 0 through 3 in use;
  the captured driver maps each DMAengine ID to hardware channel ID plus one.
  This shows allocated clients, not which peripheral owns each channel, and
  exposes no descriptor or script progress. The generic ``bytes_transferred``
  counter is not updated by the captured driver's peripheral-stream paths, so
  its zero value does not establish inactivity. These observations still do
  not prove SSI-to-SDMA data attribution or sample movement. STX0 writes and
  decoded RX0/RX1 input update SFCSR counts up to the documented one-word
  holding register or 15-word FIFO capacities. SRX0/SRX1 reads remove the
  oldest queued word; overflow drops input and sets ROE0/ROE1 until W1C. FIFO1
  input requires SSIEN, RE and two-channel mode. Clearing SSIEN resets
  occupancy. The host-only SSI1 ``tx0-shift`` stimulus moves one stored FIFO0
  word into modeled TXSR when SSIEN and TE are enabled; qtests cover FIFO order,
  FIFO overflow retention, TDE0/TFE0 and IRQ/DMA transitions, and ignored events
  when disabled or empty. It does not
  model shift timing, output pins, FIFO1 shifting or codec delivery. Other
  unimplemented causes remain unsupported or zero by policy. Status is projected
  synchronously on reads, without silicon's
  next-word-first-bit update timing. SIER retains its 25-bit value; IRQ level
  uses SSIEN, TE, TIE and the selected FIFO0/FIFO1 TFE/TDE status enable.
  Other SIER sources, SDMA dispatch/transfers, serial pin sampling
  and I2S framing, physical TX output and codec routing remain unmodeled.
  With FIFO0 disabled, TFE0 remains high by
  policy. Analog audio, ASRC conversion, SDMA script execution
  beyond the bounded channel-0 PM copy, and general descriptor scheduling are
  also not modeled.
  A read-only target regmap sample during active playback and capture reports
  ``CHIP_ANA_CTRL=0x0026``. The captured codec driver fully writes ``0x0022``
  during initialization, then the selected LINE_IN capture mux sets bit 2.
  This register state is covered by qtest; analog effects and audio samples
  remain outside the model.
  The captured regmap reports ``CHIP_ANA_POWER=0x57fb`` during active streams;
  the model implements its documented ``0x7060`` reset and writable register
  storage only. Supply sequencing and analog power effects are not modeled.
  The target regmap reports ``CHIP_CLK_CTRL=0x0023`` at offset ``0x0004``;
  the model implements the documented ``0x0008`` reset and read-only bits
  15:6. Clock generation and I2S timing remain unmodeled.
  ``CHIP_SSS_CTRL`` resets to ``0x0010``; QEMU returns zero for its write-only
  bits 1:0 because the data sheet does not specify readback values. Routing
  effects are not modeled.
  ``CHIP_DIG_POWER`` reads as ``0x0063`` at offset ``0x0002``; reset and RO
  bits 15:7 are modeled, but power-domain effects are not.
  ``CHIP_LINREG_CTRL`` reads as ``0x0008`` at offset ``0x0026``; reset and RO
  bits 15:7 are modeled, but regulator and charge-pump effects are not.
  ``CHIP_PLL_CTRL`` reads as ``0x8312`` at offset ``0x0032`` with its
  documented reset modeled. ``CHIP_CLK_TOP_CTRL`` reads as ``0x0008`` at
  offset ``0x0034`` with reset and RO bits 15:12 modeled. PLL lock and clock
  generation are not modeled.
  ``CHIP_ANA_STATUS`` at ``0x0036`` resets to zero and is read-only. The target
  regmap reports ``0x0017``, including a PLL-lock indication and reserved low
  bits that differ from the manual. QEMU does not synthesize PLL-lock or
  headphone-short status.
  ``CHIP_REF_CTRL`` at ``0x0028`` resets to zero with reserved bits 15:9
  read-only; the target reports ``0x0120``. Register fields are stored, but VAG
  voltage, analog bias and slow-ramp/pop effects are not modeled.
  ``CHIP_SHORT_CTRL`` at ``0x003c`` resets to zero with reserved bits 15, 11
  and 7 read-only; the target reports zero and captured Linux writes zero.
  QEMU does not generate headphone short-detect status or analog trip events.
  ``CHIP_PAD_STRENGTH`` at ``0x0014`` resets to ``0x015f``. Table 23 marks
  bits 15:14 and defined drive fields 9:0 read/write; reserved bits 13:10 have
  no access metadata and remain generic storage. Captured Linux writes
  ``0x015f`` while target regmap debugfs reports ``0x035f``; this cache-visible
  discrepancy is retained. QEMU does not model electrical pad-drive strength.
  ``CHIP_I2S_CTRL`` reads as ``0x01b0`` at offset ``0x0006``; its reset and
  read-only bits 15:9 are modeled, but framing and samples are not.
  GPIO keys and red/blue LEDs are wired to their captured GPIO pins.
* The shared eMMC model exposes the captured 2 MiB boot partitions and 512 KiB
  RPMB extent. The RPMB payload/key were not exported, so the example above
  supplies a zero-filled RPMB extent rather than captured RPMB data. The
  supplied-DTB baseline has not reached the root filesystem; a diagnostic
  graphics-disabled-DTB run
  mounted the root filesystem read-only and emitted its marker, but does not
  validate the supplied board boot path.

Running tests
-------------

The board qtest checks machine topology, eMMC CMD6 user/boot0/boot1 selection
with isolated CMD17 reads, captured eight-block CMD18 streams stopped by
CMD12, and finite two-block Auto CMD23 reads/writes. It checks i.MX MIX_CTRL
readback, CMD25 write/readback, card transfer-state completion and migration
of the Auto CMD23 argument and MIX_CTRL state. Other covered behavior includes
the captured AT24C01 image,
16-byte page-boundary wrap, ordinary write/reset and persistence behavior,
ADV7280 I2C defaults/map/reset/power and lock/unlock INTRQ status, mask,
clear, polarity, duration and migration
and captured GPIO behavior, ST1633I probe/report/reset behavior, SGTL5000 I2C
control transfers, SSI1 probe setup, TX FIFO0/FIFO1 occupancy, TFE0/TFE1 and
TDE0/TDE1 status, RX0/RX1 FIFO/status, receive IRQ selection and aggregate RX
DMA-request behavior, FIFO0/FIFO1 transmit IRQ and aggregate TX DMA-request
behavior, SSI FIFO migration, AUDMUX/ASRC/SDMA register
behavior, channel-0 PM-copy behavior,
SNVS LP RTC counter/alarm and IRQ behavior, GPC and MMDC register behavior,
including the DCD-derived MMDC startup values and MAPSR status transition,
active-low GPIO key transitions, GPIO LED output traces, SDIO identification,
rejected transfers, the CSR function-1 page-backed windows, CMD0/system-reset
policy and migration; the SDIO pending-function/DAT1/CARD_INT/GIC path;
RTC reset and calendar behavior; PCF8563 alarm/countdown/CLKOUT and migration;
PWM channel reset values, PWM3 FIFO, FE interrupt, SWR and migration,
the CCM-gated PWM high-frequency inputs, target PWM3 66 MHz rate, CCGR4 gates,
selected PFD2 gate disable/enable, invalid PFD fractions, parent divider
changes, reset and clock migration, PWM3 counter progression/prescaling/wrap,
reset, gated-clock pause/resume, POUTC output transitions and migration,
IPUv3H ``IPU_CONF`` mask/reset/placeholder and migration behavior, the
CPMEM sparse channel-parameter storage/reset/migration, DMFC configuration
register reset/masks/storage/migration, DC map pointer/data
and target-observed UGDE register-0 storage/migration,
DI0 base clock-generator field masks/reset/storage/migration,
CCM-to-IPU1 DI0 clock route, PFD/divider/gate changes and clock migration, the
separate LDB DI0 serializer-root clock and its independent IPU/LDB gates,
parent/divider changes, reset and migration, and IOMUXC GPR0/GPR1/GPR2/GPR3
reset, masks,
LVDS selectors, unsupported-offset logging and
migration behavior; the SD4_DAT1 mux reset, ALT2 PWM3 route, ALT1/ALT5
disconnection and reset behavior; and the SD4_DAT1 pad-control register reset,
field/reserved masks, write/readback, logical-route independence, reset and
migration.
Run it from the QEMU source root:

::

   meson test -C builds/build-arm-came-xts7 -v qtest-arm/came-xts7-test

The named build directory contains the ARM system emulator and qtest binaries.

References
----------

* Machine wiring: ``hw/arm/came-xts7.c``.
* Shared SoC: ``hw/arm/fsl-imx6.c`` and ``include/hw/arm/fsl-imx6.h``.
* Board verification: ``tests/qtest/came-xts7-test.c``.
* IPUv3H register and parameter-memory subsets: NXP i.MX 6Solo/6DualLite
  Reference Manual, Rev. 3, §§38.4.2.10 (CPMEM), 38.5.1 (IPU_CONF),
  38.5.39 (IPU_DISP_GEN), 38.5.44 (IPU_MEM_RST), §§38.5.151–156
  (CSI0 setup registers) and
  38.5.194–195 (DI0 base clock generator), 38.5.197/206
  (DI0 sync-wave generator 2), 38.5.198–204/207–213
  (DI0 sync-wave generators 3–9), 38.5.215 (DI0 data-wave generator),
  §§38.5.322–325 (DC_DISP_CONF1), 38.5.334–360 (DC map configuration),
  38.5.361 and 38.5.365 (UGDE event-register-0 control
  words), 38.5.384–390 (DMFC configuration registers); Linux IPUv3 Common
  Module and display drivers.
* CCM display-clock subset: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §18.6.9, §18.6.12, §18.6.14, §18.7.17 and pp. 804–806; NXP Linux 3.14.28
  ``arch/arm/mach-imx/clk-imx6q.c``.
* LDB DI0 serializer clock root: NXP i.MX 6Solo/6DualLite Reference Manual,
  Rev. 5, §9.3 pp. 463–464, CCM clock tree pp. 780–781 and §18.6.26; captured
  Linux 3.14.28 ``arch/arm/mach-imx/clk-imx6q.c``.
* PWM clock route: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3, §52.3
  and Table 52-2; NXP Linux 3.14.28 ``arch/arm/mach-imx/clk-imx6q.c``.
* IOMUXC GPR subset: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §37.4.3–§37.4.4 and §40.6; NXP Linux 3.14.28 ``drivers/video/mxc/ldb.c``.
* SD4_DAT1 mux: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3, §37.4.205;
  NXP Linux 3.14.28 ``arch/arm/boot/dts/imx6dl-pinfunc.h`` and
  ``drivers/pinctrl/pinctrl-imx.c``.
* SD4_DAT1 pad control: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §37.4.455; captured Linux pin function and DTS; read-only live target probe.
* AUDMUX v2 port 1/4 control setup: captured Came DTS, NXP Linux BSP
  ``sound/soc/fsl/imx-sgtl5000.c`` and ``sound/soc/fsl/imx-audmux.c``,
  ``include/dt-bindings/sound/fsl-imx-audmux.h``, existing AUDMUX qtest, and
  fresh read-only Unit111 register reads. This confirms the stored profile;
  signal routing and audio dataflow remain unsupported.
* AUDMUX4 IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §37.4.53–§37.4.57, §37.4.250–§37.4.253 and §37.4.482–§37.4.487; captured
  ``imx6dl-pinfunc.h``, diagnostic DTS and read-only live target probe.
* I2C3 IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §§37.4.79, 37.4.127, 37.4.136, 37.4.323, 37.4.371, 37.4.380 and
  37.4.537–37.4.538; captured ``imx6dl-pinfunc.h``, ``pinctrl-imx.c`` SION
  decoding, diagnostic DTS and read-only live target probe.
* I2C2 IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §§37.4.144, 37.4.149, 37.4.394, 37.4.399, 37.4.535 and 37.4.536; captured
  ``imx6dl-pinfunc.h``, ``pinctrl-imx.c`` SION decoding, diagnostic DTS and
  read-only live target probe.
* I2C1 IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §§37.4.82, 37.4.89, 37.4.326, 37.4.333, 37.4.533 and 37.4.534; captured
  ``imx6dl-pinfunc.h``, ``pinctrl-imx.c`` SION decoding, diagnostic DTS and
  read-only live target probe.
* UART3/UART4 IOMUXC groups: NXP i.MX 6Solo/6DualLite Reference Manual,
  Rev. 3, §§37.4.84–86, 37.4.141, 37.4.146, 37.4.328–330, 37.4.391,
  37.4.396, 37.4.573 and 37.4.575; captured ``imx6dl-pinfunc.h`` and DTS,
  plus read-only Unit111 pinctrl ownership/register samples. The existing GPR
  child stores mux, pad-control and RX daisy-select words; it does not route
  UART signals to electrical pads or external connectors.
* IOMUXC ``hoggrp`` GPIO_2/EIM_D19/GPIO_4 groups: NXP i.MX 6Solo/6DualLite
  Reference Manual, Rev. 3, §§37.4.80, 37.4.133, 37.4.135, 37.4.324,
  37.4.377 and 37.4.379; captured ``imx6dl-pinfunc.h`` and DTS, plus
  read-only Unit111 pinctrl ownership and register samples. The existing GPR
  child stores six mux/pad words; GPIO direction, board nets and electrical
  pin behavior are not implied.
* USDHC2 SDIO IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference Manual,
  Rev. 3, §§37.4.185–37.4.190, 37.4.435–37.4.440 and 37.4.582; captured
  ``imx6dl-pinfunc.h``, diagnostic DTS, Linux SDIO enumeration and read-only
  live target probe.
* USDHC3 eMMC IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference Manual,
  Rev. 3, §§37.4.191–37.4.200, 37.4.441–37.4.450 and 37.4.583; captured
  ``imx6dl-pinfunc.h``, diagnostic DTS/Linux eMMC boot log and read-only live
  target probe.
* USDHC1 SD-slot IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference Manual,
  Rev. 3, §§37.4.179–37.4.184, 37.4.429–37.4.434 and 37.4.580; captured
  ``imx6dl-pinfunc.h``, diagnostic DTS/SD-card enumeration and read-only live
  target probe.
* FEC ``enetgrp-4`` IOMUXC pin group: NXP i.MX 6Solo/6DualLite Reference
  Manual, Rev. 3, §§37.4.117–37.4.126, 129–130, 361–370, 373–374 and
  510–511, 513–514, 517; captured ``imx6dl-pinfunc.h``, enabled FEC DTS,
  Linux pinctrl debugfs owner/state and read-only Unit111 probe.
* ADV7280 CSI0 ``ipu1grp-6`` IOMUXC group: NXP i.MX 6Solo/6DualLite Reference
  Manual, Rev. 3, §§37.4.17–24, 32–34, 214–221, 229–231; captured
  ``imx6dl-pinfunc.h``, enabled ADV7280 DTS and read-only Unit111 pinctrl/MMIO.
* ST1633I GPIO IOMUXC pin groups: NXP i.MX 6Solo/6DualLite Reference Manual,
  Rev. 3, §§37.4.138, 37.4.382, 37.4.145 and 37.4.395; captured
  ``imx6dl-pinfunc.h``, diagnostic DTS and read-only target samples.
* A fresh 2026-12-12 Unit111 pinctrl debugfs inventory reports 64 owned pins
  across 13 function/group pairs: AUDMUX4, FEC, hog, I2C1/2/3, CSI0, PWM3,
  UART3/4 and USDHC1/2/3. These pairs match the active GPR register subsets
  already recorded above. Ownership and pad readback do not establish
  electrical routing or endpoint traffic; no additional active group was
  identified in this sample.
* SDIO interrupt behavior: SDIO Simplified Specification v3.00, section 8.1.
* GPU block overview: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §§9.7–9.8. These sections do not specify the Vivante core register values
  used by the captured Linux driver.
* GPU core identity and software path: NXP i.MX 6 Linux Reference Manual,
  Rev. L3.14.28_1.0.0-ga, §§13.1–13.1.1.1; identifies Solo/DualLite GPU cores
  as GC880 3D and GC320 2D and points to the processor reference manual for
  hardware programming details.
* GC880 resolve channel order: Etnaviv's public ``rnndb/state_3d.xml`` defines
  ``RS_CONFIG.SWAP_RB`` at bit 29 as swapping red and blue. It documents the
  field but does not establish which resolve layouts the XTS7 galcore submits.
* PE2.0 2D transparency selector and key registers: Etnaviv's public
  ``rnndb/state_2d.xml`` (``2D_SRC_CONFIG``, ``2D_SRC_COLOR_BG`` and
  ``2D_TRANSPARENCY_KIND``). The reference is mutable and does not establish
  that the captured target driver submits a color-key operation.
* GC320 alpha factors and blend-state encoding: Etnaviv's public
  ``rnndb/state_2d.xml`` (``2D_ALPHA_CONTROL``, ``2D_ALPHA_MODES`` and
  ``2D_COLOR_MULTIPLY_MODES``), ``attic/test2d/bitblt2d_alpha.c``, NXP i.MX
  6Solo/6DualLite Reference Manual, Rev. 3, §§32.4.1.15–32.4.1.16, and NXP
  i.MX 6 Linux Reference Manual, Rev. L3.14.28_1.0.0-ga, §12.2.3. NXP defines
  SRC_OVER factors and documents alpha-channel blits as accelerated; it does
  not specify byte rounding or prove the XTS7's proprietary command stream.
* GC320 source rotation: Etnaviv's public ``rnndb/state_2d.xml`` defines the
  ``DE_ROT_MODE`` values, ``DE_ROT_ANGLE.SRC`` field and ``ROT_ANGLE`` register
  at 0x12bc. ``attic/test2d/bitblt2d_rotate.c`` demonstrates the FE/GC320
  ``BIT_BLT`` rotation workload using the dedicated source rotation
  configuration. ``SRC_ROTATION_CONFIG`` at 0x1208 provides width and enable;
  ``SRC_ROTATION_HEIGHT`` at 0x12b8 provides height. Round 335 uses the
  documented ``ROT180`` source encoding; Round 336 implements dedicated 90
  degree source rotation. Neither pixel mapping has been compared against
  physical GC320 output.
* GC880 occlusion-query result semantics: Etnaviv's public
  ``etnaviv_query_acc_occlusion.c`` uses 64-bit result slots, programs
  ``OCCLUSION_QUERY_ADDR`` on resume and writes ``0x1df5e76`` to
  ``OCCLUSION_QUERY_CONTROL`` on suspend. This supports the modeled result
  width and enable/disable sequence, but does not define all GC880 edge cases.
* GPU core clock gates and resets: captured Linux ``clk-imx6q.c`` maps the
  i.MX6DL GPU2D/GPU3D core gates to CCGR1 bits 24/26. Captured
  ``gc_hal_kernel_platform_imx6q14.c`` obtains per-core reset controls and its
  SRC fallback uses SCR bits 4/1 for GPU2D/GPU3D. This is software/driver
  evidence; target GPU MMIO or reset-effect readback was not captured.
* IPU channel-23 EOF/NFACK: NXP i.MX 6Solo/6DualLite Reference Manual, Rev. 3,
  §38.5.54 identifies ``IPU_INT_STAT_3[23]`` as IDMAC_NFACK_23; captured
  ``mxc_ipuv3_fb.c`` assigns ``IPU_IRQ_BG_SYNC_NFACK`` to the background
  framebuffer and enables that cause for ``MXCFB_WAIT_FOR_VSYNC``. The live
  target mode is 1024x600 progressive at 44 Hz. Round242 models NFACK; captured
  ``ipu-v3.h`` assigns ``IPU_IRQ_BG_SYNC_EOF`` to IRQ 23, and Round243 models
  its W1C status and interrupt-enable gating at the measured frame boundary.
  The diagnostic observes EOF status, but INT_CTRL_1[23] is disabled, so its
  lack of a flip-timeout message does not prove the driver waited for or serviced
  EOF. It does not show rendered MegatronUI pixels or app-level touch use.

Round 330 adds packed YUY2 (``Y0 Cb Y1 Cr``) and UYVY
(``Cb Y0 Cr Y1``) input to the GC320 vertical filter. The FE fixtures check
BT.601 and BT.709 conversion before the stored nine-tap 1.14 kernel, complete
guarded output, FE completion/EVENT 5, migration of the selected format,
color-space state and kernel, reset retention, and pre-effect rejection for
misaligned and wrapping source addresses. Packed rows use pair-aligned four-
byte reads. This is Etnaviv-format qtest coverage rather than an XTS7 capture;
mirrored phases 17–31, other vertical source formats, physical pixel parity,
and proprietary ``galcore`` compatibility remain unverified.

Round 331 adds planar YV12 4:2:0 input to the GC320 vertical filter. Each tap
uses one luma sample and subsampled U/V at half the source x/y coordinates;
PE_CONTROL selects limited-range BT.601 or BT.709 conversion before the nine-tap
kernel. The deterministic fixture checks full guarded output in both color
spaces, FE DMA/EVENT5, migrated format/plane pointers/color selector and kernel
reuse, reset retention, and no-effect rejection for a wrapping V-plane span.
This remains Etnaviv-format qtest coverage, not an XTS7 proprietary submission;
other vertical formats, mirrored phases, physical pixel parity, and `galcore`
compatibility remain unverified. YV12 plane mapping is also unresolved: the
Etnaviv planar example assigns its second file plane to UPLANE and third to
VPLANE, opposite Linux YV12 order, and neither that example nor a physical
capture validates the mapping used by this fixture.

Round 332 adds mirrored polyphase rows 17–31 to both GC320 horizontal and
vertical filtering. The five fractional coordinate bits select one of 32
nine-tap rows; Etnaviv documents 17 stored rows with the second half mirrored.
The model maps phase ``p`` to stored row ``32 - p`` and reverses the tap order.
An Etnaviv-format fixture checks exact guarded A8R8G8B8 output at phases 17,
24, and 31 on both axes, FE DMA and EVENT5, reset followed by full kernel
reload, and migrated kernel-table reuse. This does not establish proprietary
``galcore`` compatibility or physical pixel parity. The exact mapping remains
a hypothesis: Etnaviv's sample generator builds stored row 0 at offset 0.5 and
row 16 at offset 0, while the documentation does not state the hardware phase
orientation or tap reversal. The qtest proves the chosen implementation's
output against its candidate reference only.

Round 333 applies both GC320 15.16 stretch factors to both filter passes.
``STRETCH_FACTOR_LOW.X`` advances source X and ``STRETCH_FACTOR_HIGH.Y``
advances source Y; the 32-bit VR source-origin registers contribute the source
window offsets. Horizontal filtering applies the nine-tap kernel in X while
selecting the scaled source row for each output row. Vertical filtering applies
the kernel in Y while selecting the scaled source column for each output
column. The deterministic fixture covers non-unity factors on both axes,
fractional origins, exact guarded pixels, FE DMA/EVENT 5, pre-effect rejects
when mapped samples exceed the source window, reset/table reload, and replay
after migration using the migrated factors, origins and kernel. The fixed-point
origin interpretation and sample rounding remain a source-derived model
assumption; no physical XTS7 parity is claimed. Other GPU operations and full
``galcore`` compatibility remain incomplete.

Round 334 adds a bounded GC320 A8R8G8B8 ``BIT_BLT`` Porter-Duff source-over
path. It selects source factor ONE, destination factor inverse source alpha,
and source-alpha premultiplication; output alpha follows ``As + Ad * (1-As)``.
The implemented subset has linear surfaces, one rectangle, source-copy ROP
state, no color keys or global alpha, and no destination premultiplication or
demultiplication; other formats and blend states are rejected. Its deterministic
Etnaviv-derived fixture checks every pixel and guard in a clipped 8x8 output,
FE DMA and EVENT 5, IRQ acknowledgement, migrated blend-state reuse, reset
register clearing with framebuffer retention, and pre-effect rejection for
unsupported blend state and inaccessible source memory. The ``+127`` rounding
rule is part of the fixture contract, not verified against the physical GC320.
NXP's i.MX 6Solo/6DualLite Reference Manual defines the SRC_OVER factors, and
the Linux Reference Manual lists per-pixel alpha blits among accelerated GC320
features. The fixture remains source-derived rather than an XTS7 ``galcore``
capture. Full GC320 behavior and AC5 remain open.

Round 335 adds one bounded GC320 source transform for linear A8R8G8B8
``BIT_BLT``: ``ROT_ANGLE.SRC=ROT180`` (5), with all other rotation fields
disabled. The command stages reversed source pixels into a 3x2 rectangle and
the Etnaviv-derived fixture checks every destination pixel and stride guard,
FE DMA, EVENT 5 IRQ acknowledgement, migrated rotation state, reset clearing
and no-effect rejection of destination rotation. Other angle encodings and
rotation on existing clear/line/stretch/filter operations are rejected. The
stretch fixture also checks the no-effect FE/EVENT behavior when ROT180 is
preloaded. The enum and register field are documented by Etnaviv; pixel mapping
and XTS7 ``galcore`` compatibility still need hardware comparison. AC5 remains
open.

Round 336 adds a bounded dedicated GC320 90-degree source rotation for one
linear A8R8G8B8 ``BIT_BLT`` rectangle. It requires the rotation-enable bit,
source surface width and source surface height; the destination rectangle has
the corresponding transposed subrectangle dimensions. A deterministic
Etnaviv-derived 3x2-to-2x3 fixture checks exact candidate clockwise pixels and
guards, FE DMA, EVENT 5 IRQ acknowledgement, migrated rotation state, reset
clearing and no-effect rejects for bad source dimensions or simultaneous
``ROT_ANGLE`` state. The Etnaviv sample uses square geometry and does not state
rotation direction or expected pixels. The selected clockwise mapping is an
unverified model assumption; a read-only SSH check of the target timed out.
XTS7 ``galcore`` parity and AC5 remain open.

Round 341 extends this dedicated source ROT90 operation to X8R8G8B8, R5G6B5,
A4R4G4B4 and A1R5G5B5. Five format-specific fixtures check exact guarded
3x2-to-2x3 pixels, FE DMA, EVENT 5 acknowledgement, migrated source-rotation
state, reset retention, and no-effect rejects for invalid source dimensions
and packed YUY2/UYVY. The Etnaviv source sample gives register and workload
setup but no enabled output pixels, direction or format matrix. Format
extension and clockwise output remain model assumptions without physical
GC320 comparison; XTS7 ``galcore`` parity and AC5 remain open.

Round 337 adds a bounded GC320 90-degree destination transform for one linear
A8R8G8B8 ``BIT_BLT`` rectangle. It requires the destination rotation-enable
bit and surface width at ``0x1230``, plus surface height at ``0x12b4``; source
rotation and ``ROT_ANGLE`` must be clear. The destination address is treated as
the backing surface, and each logical source-copy pixel is written at the
candidate clockwise transposed coordinate. A generated 3x2 workload checks all
pixels in an 8x8 guarded destination, FE DMA, EVENT 5 IRQ acknowledgement,
migrated register reuse, reset clearing and no-effect rejects for invalid
surface dimensions and simultaneous source rotation. Etnaviv documents the
registers but its public sample disables destination rotation and gives no
expected output or direction. Clockwise mapping remains an unverified model
assumption; XTS7 ``galcore`` parity and AC5 remain open.

Round 338 extends that candidate destination-rotation BIT_BLT to the three
supported 16-bit source/destination formats R5G6B5, A4R4G4B4 and A1R5G5B5.
Each generated 3x2 logical source workload checks every 8x8 backing pixel and
guard, FE DMA, EVENT 5 acknowledgement, migrated register reuse, reset and
no-effect rejection for invalid dimensions or simultaneous source rotation.
The Etnaviv register description does not restrict destination rotation by
format, but the public sample uses A8R8G8B8 and disables destination rotation.
The 16-bit enabled path is therefore an explicit model assumption. Physical
direction and XTS7 ``galcore`` parity remain unverified; AC5 stays open. Packed
YUY2/UYVY requests are rejected before framebuffer, FE or interrupt effects;
their shared-chroma rotation semantics are not implemented.

Round 339 extends PE2.0 source and destination color-key range handling to
R5G6B5, A4R4G4B4 and A1R5G5B5 BIT_BLT operations. A source pixel inside the
inclusive source range is transparent; a destination pixel outside the
inclusive destination range is preserved. The implementation compares packed
16-bit pixels and rejects key values above 0xffff, malformed ranges and packed
YUY2/UYVY before memory, FE or IRQ effects. Deterministic fixtures check exact
guarded output, FE/EVENT 5, migration replay and reset retention for all three
formats. Etnaviv describes keys in the corresponding surface format but its
public BIT_BLT sample disables transparency, so enabled RGB16 key output is a
QEMU model assumption. XTS7 ``galcore`` parity and AC5 remain open.

Round 340 adds one-rectangle linear ``BIT_BLT`` support for aliased source and
destination surfaces. QEMU reads the bounded source rectangle before its first
destination write, so horizontal and vertical overlapping moves preserve the
original source pixels in both directions. Deterministic fixtures cover
X8R8G8B8, A8R8G8B8, R5G6B5, A4R4G4B4 and A1R5G5B5. Qtests verify exact guarded
8x8 output, EVENT 5, FE completion, migration replay, reset retention, and
pre-effect rejects for invalid source bounds and overlapping YUY2. The NXP
i.MX 6Solo/6DualLite Linux Reference Manual Rev. L3.0.35_4.1.0 §14.3 lists
same-format rectangle copies with possible overlap among GC320-backed EXA
operations; Etnaviv's public BIT_BLT sample uses separate buffers. XTS7
``galcore`` overlap stream parity and physical output remain unverified; AC5
stays open.

Round 342 audits the GC880 resolve channel order against Etnaviv's
``RS_CONFIG.SWAP_RB`` field in ``state_3d.xml``. Linear A8R8G8B8 resolve now
accepts config ``0x20000606`` and exchanges source bytes 0 and 2 while copying
each row. A 2x2 qtest uses distinct channel values, source and destination row
padding, surrounding guards, FE completion, event IRQ acknowledgement and
reset. The captured XTS workload instead uses the supertiled ``0x20000686``
configuration; its pre-change target surface differs from the active scanout
only by the explicitly requested red/blue swap, and the active framebuffer
matches the QMP screenshot pixel for pixel. That channel-order result does not
settle the reported garbled-text issue. Round363 separately replays the
Starting UI label draw and compares a cropped output against the physical
unit's framebuffer; the remaining screen-wide and later UI behavior still
needs verification. AC5 remains open.

Round 361 corrects GC880 render-target layout handling. Etnaviv documents
renderable surfaces as 4x4 tiled or 64x64 supertiled; ``PE_COLOR_FORMAT`` bit
20 selects the latter. The renderer previously treated bit 20 clear as a
linear surface, so it wrote ordinary tiled targets with the wrong memory
layout. This affected the captured atlas producer at ``0xffec0b64``: its
``0x06010f10`` target at ``0x2d1d67c0`` is later sampled as a tiled A8 texture.
The model now writes and reads normal 4x4 tiled render targets, while preserving
the captured supertile path. Frame695 qtests compare rendered output pixels,
the complete tiled-to-linear resolve, memory guards, FE completion and EVENT
IRQ against Etnaviv-derived expectations. The captured A8 glyph qtest checks
five independent shader/sampler output samples with at most one RGB code value
of fixed-point tolerance. NXP's i.MX6Solo/6DualLite Reference Manual Rev. 3,
Table 33-5, page 1631 gives five texture-coordinate fraction bits; the exact
``ROUND_UV`` operation remains a fixture-calibrated interpretation, not a
physical-GPU parity claim. The old atlas fixture came from a pre-fix QEMU run.
Round363 adds a later proprietary-workload capture and an independent physical
fb0 crop for the centered Starting UI label. Its qtest replays the 204-vertex
draw, measures a mean RGB error of 2.93 codes against the physical crop
(maximum 20), then checks the captured supertile resolve's red/blue swap and
destination guards. This evidence is localized to one label and does not prove
full-screen output or resolve-to-IPU scanout parity. The Round313 screenshot's
horizontal bands are consistent with the earlier tiled-as-linear texture
interpretation, but the screenshot is rendered output rather than raw atlas
memory. Other glyphs, the full Qt home screen and AC5 remain open.

Round364 also enables the GC880 pixel shader to select texture samplers 0
through 11. Its qtest reruns the captured Starting UI label through sampler 1
while sampler 0 reads a transparent decoy, then checks the same physical
framebuffer crop and captured resolve. This verifies sampler selection with a
guest-visible draw. Mesa's Etnaviv driver builds sampler state per view in
``src/gallium/drivers/etnaviv/etnaviv_texture_state.c``. The capture remains
proprietary XTS evidence. Vertex-shader texture sampling, additional
simultaneous slots, complete screen output and AC5 remain open.

Round365 adds GC880 pixel-texture format ``R5G6B5`` (format code ``0x0b``),
using little-endian 16-bit texels expanded to normalized RGB and opaque alpha.
The focused FE draw tests the format through nearest and bilinear sampling
with an independently generated packed texel, exact guest output, guards,
FE completion and EVENT 5. The 1x1 fixture makes both filter modes return the
same texel, so it checks format decoding through each path but does not measure
interpolation between texels. An unsupported format leaves the color target
unchanged while the FE command itself still completes. Etnaviv's register
database defines code ``0x0b`` and its Gallium translation maps
``PIPE_FORMAT_B5G6R5_UNORM`` to this code. This fixture uses Etnaviv-derived
format semantics with XTS7-captured geometry and vertex state; it is not a
captured XTS7 RGB565 workload. It does not establish that the proprietary
``galcore`` driver uses this format. Other texture formats, broader filtering,
complete screen output and AC5 remain open.
