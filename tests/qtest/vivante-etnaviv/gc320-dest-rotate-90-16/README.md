# GC320 16-bit destination rotation fixtures

These fixtures extend the Etnaviv-derived candidate destination-rotation
workload to the GC320 formats R5G6B5, A4R4G4B4, and A1R5G5B5. Etnaviv's
`rnndb/state_2d.xml` describes the width/enable and height fields without a
format restriction, while its public rotation example uses A8R8G8B8 and
disables destination rotation. The 16-bit enabled path is therefore an
explicit model assumption, not silicon evidence.

Each workload uses one linear 3x2 logical source rectangle in 8x8 source and
destination surfaces. It checks the candidate clockwise transposed output and
all guard pixels. The files are generated with `python3 generate.py`; they
are deterministic test inputs, not captured XTS7 `galcore` streams.
