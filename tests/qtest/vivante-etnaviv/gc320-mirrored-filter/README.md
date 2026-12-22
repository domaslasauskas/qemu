# GC320 mirrored polyphase filter fixture

This deterministic fixture drives horizontal and vertical GC320 filter blits
at phases 17, 24 and 31. The 17 stored rows hold nine signed 1.14 coefficients
each. Etnaviv's `doc/2d.md` describes a 5-bit fraction selecting one of 32
coefficient rows and says only 17 rows are stored because the other half
mirrors the first. The sample `filterblt2d.c` generates row 0 at offset 0.5 and
row 16 at offset 0, but neither source specifies hardware phase-to-row
orientation or tap reversal. The model and expected outputs use a candidate
transform: phase `p > 16` maps to row `32 - p` with reversed taps. This mapping
remains a hypothesis without target capture or physical pixel parity.

Each axis/phase command programs an asymmetric source pattern and filter table,
then writes an interior 6x6 destination rectangle. Expected surfaces retain
0xa5 guard bytes around the result. One stored row includes a negative signed
1.14 coefficient to exercise sign extension. The qtest checks exact output, guards,
FE-DMA advance and EVENT5. It resets and reprograms the kernel for each command,
and migrates the vertical phase-24 case before replaying without reloading the
kernel table.

`generate.py` uses Python's standard library to create six Etnaviv-format FE
commands, two input surfaces and six complete expected surfaces. Provenance:
Etnaviv repository snapshot
`b8c8a578b61cee36425a876db8ce17aefeaa1273`, `doc/2d.md` filter-kernel section;
GC320 operation and conversion context: NXP i.MX6Solo/DualLite Reference
Manual Rev. 3, §§32.4.1.11–32.4.1.13. This is a source-derived protocol test,
not an XTS7 proprietary capture or physical-pixel-parity claim. Pixel results
prove the implementation follows the stated candidate transform, not that the
unknown target row orientation has been confirmed.
