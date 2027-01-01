# Original Xbox campaign RAM measurements

## R98: stock 64 MiB, maximum retail PC draw distance

Seven separate Xemu boots ran the original N64 frontend through ordinary
mission selection, native Xbox mission initialization, and the first 90
rendered game frames. The same native title configuration used the fixed
stock PC upper draw-distance targets (16 near, 24 far), with original
view selection and mission exceptions intact. Audio was disabled.

The Xbox kernel reports 64 MiB total physical memory. The following
measurements use available physical pages from `MmQueryStatistics`, not
a process-only heap estimate. Used RAM is total minus available RAM,
including system and graphics allocations in unified memory. Values are
MiB (1024² bytes), rounded to two decimal places.

| Mission | Before init used | After init used | Frame 90 used | Peak sampled flight used | Lowest sampled free | Frame 90 GSYS requested |
|---|---:|---:|---:|---:|---:|---:|
| Mos Eisley (0) | 40.49 | 47.60 | 48.82 | 48.82 | 15.18 | 19.61 |
| Barkhesh (1) | 44.24 | 48.86 | 49.71 | 49.71 | 14.29 | 19.74 |
| Nonnah (2) | 40.45 | 48.13 | 48.96 | 48.96 | 15.04 | 19.53 |
| Corellia (3) | 40.53 | 49.20 | 49.97 | 49.97 | 14.03 | 19.76 |
| Kile II (7) | 41.26 | 48.74 | 48.58 | 48.58 | 15.26 | 19.50 |
| Kessel mission 1 (8) | 40.86 | 48.59 | 49.37 | 49.37 | 14.63 | 19.38 |
| Calamari (15) | 41.27 | 48.32 | 47.85 | 47.85 | 15.68 | 19.55 |

Each mission had 90 successful per-frame kernel statistics samples. The
lowest sampled free value includes the immediate pre-/post-initialization
samples as well as the flight minimum. All seven had a verified guest
frame-90 receipt and normal emulator QMP quit. The Kessel shell supervisor
exited with a wrapper error after the emulator's verified clean quit;
the independent raw QMP and guest receipt verification passed.

Corellia has the smallest measured headroom of this initial group:
14.03 MiB. These are early-flight and boundary snapshots, not whole-level
peak estimates. Unobserved transient allocation peaks, audio allocations,
heavy sustained combat, and remaining campaign/bonus missions are not
established by this sample. GSYS requested bytes are a separate internal
allocator measurement, not additional physical RAM to add to the total.
The diagnostic observers, original game data and raw logs remain private.
