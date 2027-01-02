# Shared projection on the original Xbox

`RS3D_NV2A_INSIDE_POSITION_REUSE=1` is an **opt-in** CPU renderer experiment. It has passed native image-correctness tests. A game-frame speedup has not been established, so it remains off by default.

The renderer can project the same transformed corner more than once when adjacent triangles share it. A 128-entry table (5,120 bytes) stores only the four projected position words from a previously successful, wholly inside triangle. A hit requires four exactly matching transformed input words and compatible floating-point state. Color, fog and UVs always come from the current corner. Screen draws, single-triangle runs and unmasked exception modes use the original path. A clipped or rejected triangle never seeds the table; an external packet flush or new draw ends the reuse interval. No geometry, LOD or draw distance is reduced.

## What passed

| Check | Result |
|---|---|
| Stock 64 MiB Xemu, native numeric fixture | 7,936 reference comparisons across the ordinary and separately instrumented builds, including 7,536 accepted and 400 refused cases. All 22,560 emitted vertex rows, output guards and observed floating-point state matched. All 288 directed early-plane rejections avoided spurious overflow. |
| Stock 64 MiB Xemu, genuine 1280×720 CRT | The ordinary candidate and reference matched in **all 921,600 pixels**. Both changed 921,598 from clear, including every pixel in the two 160-pixel side pillars. A separately retired poison frame matched all 921,600 pixels between the captures. |
| Actual GPU submissions | 192 input triangles became 230 emitted triangles, 690 exact pretransformed rows in two packets. Three actual display generations retired. Only after capture, a separate instrumented pass reproduced both packets and witnessed 66 partial and 52 full three-corner hits. |
| Host and native code controls | Separate 480p/720p host tests matched 852 ordered packets and 206,475 rows per raster. Three real unmasked numerical faults occurred at the same stock instruction on the host. In the pinned Xbox object the 368-byte position projection was unchanged, and unmasked calls still reference the original clipper. |

The GPU fixture verified device shutdown; the harness issued a normal QMP quit after each sealed receipt. These are synthetic correctness tests, not a game benchmark, an audio test or a physical-console result. The next gates are actual 720p game reuse demand and comparable in-game timing with and without the switch; physical Xbox sustained frame rate requires its own measurement.

Sources: [numeric and ordered submission tests](../../tests/xbox/inside-position-reuse/) and [real GPU capture fixture](../../tests/xbox/inside-position-reuse-gpu/).
