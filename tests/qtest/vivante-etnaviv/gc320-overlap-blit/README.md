# GC320 overlapping BIT_BLT fixtures

The NXP i.MX 6Solo/6DualLite Linux Reference Manual Rev. L3.0.35_4.1.0,
Chapter 14 §14.3, lists same-format rectangular copies with possible
source/target overlap among accelerated X11 operations. Etnaviv's public
`bitblt2d.c` provides the non-overlap FE/GC320 state layout; it does not
demonstrate aliases. These deterministic fixtures adapt that layout and are
not captured XTS7 `galcore` streams or physical output.

The generator creates X8R8G8B8, A8R8G8B8, R5G6B5, A4R4G4B4 and A1R5G5B5
surfaces. Each format has right, left, down and up rectangle moves inside one
aliased 8x8 backing surface. Expected pixels are calculated from an immutable
pre-draw snapshot. Fixtures include a complete command stream and an event/draw
tail for migration replay. Regenerate them with `./generate.py`.
