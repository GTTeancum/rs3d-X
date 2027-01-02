# Reading a buffered Xbox profile

This tool reads the final CSV the test title writes to `E:\rs3d-hw-NNN.csv`. Copy the completed file off the console. No SDK or game assets are required to read it; use Python 3.

```sh
python3 tools/xbox/report-hw-profile.py rs3d-hw-000.csv --require-stock64 --require-native720 --require-positive-retirement --require-no-drops
python3 tools/xbox/report-hw-profile.py rs3d-hw-000.csv --json
python3 tests/xbox/hw-profile-report/test_report.py
```

The arithmetic uses positive frame-end clock stamps and confirmed CRT retirements over **the same first-to-last endpoint interval**, not the number of rows divided by drawn CPU time. The first row is the starting endpoint, not an extra interval. Actual physical console versus emulator provenance must be supplied separately. P50/P95/P99 and maximum are nearest-rank frame intervals, including time between backend calls. “Late” strictly exceeds 1/30 second. The JSON lists every interval with its frame number; no new confirmed generation is *not* a measured count of physical vblanks that repeated the prior image. Thirty- and sixty-interval rolling minima are included when present. One quiet scene is not proof of a campaign-wide minimum.

Whole-console RAM is reported in 4-KiB pages and MiB, including the profiling buffer. The hardware arena high-water is a lifetime counter, not a per-frame size; queue rows are accepted TL corners and refused rows are reported independently. Hardware packets mean actual successful native draw packet calls, not the number of NV097 register writes. Logic, original HAL construction, display-list gather, CPU submission, previous flip, and inner waits are distinct. Decode is part of gather; begin/draw/end are parts of submit. Do not add FIFO, vblank, and arena waits to these enclosing phases. Previous-image presentation precedes current geometry submission.

For textures, `material` in a detail event is a scoped ModernTex resolver slot, **not** a unique asset or HAL material. Unknown metadata is unsigned `4294967295`, not zero bytes. Successful creates query allocated size; successful update/free may omit it. Detail overflow means some individual events were not retained; the per-row aggregate still counts them. Hangar rows report only stable original selections and actual RAM readings. A car-cheat flag alone is not a Buick selection. The three hangar states are a coherent 80-word export, “no prior session,” or “writer busy”; the latter two never yield invented memory numbers.

The reader rejects partial/truncated files, backwards/saturated or inconsistent clocks, missing/unsupported fields, invalid generation ordering, nonconsecutive frames, impossible queue/presentation/RAM data, invalid hangar records, and count/trailer mismatches. It does not repair a file or interpolate missing samples. `--allow-legacy` is for explicitly unqualified inspection of early files without inner-clock/raster/hangar metadata; it cannot turn omitted capabilities into evidence.

On a queue refusal, the ordinary title intentionally logs the failure. The reader preserves the recorded loss and marks any captured timing as **not comparable to a clean workload** (both missing geometry and exceptional failure I/O). `--require-no-drops` rejects it for a performance run; omit that flag when diagnosing the loss.
