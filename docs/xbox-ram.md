# Original Xbox campaign RAM measurements

## R98: stock 64 MiB, maximum retail PC draw distance

All sixteen main campaign missions were tested in separate Xemu boots
through the original N64 frontend, ordinary mission selection, native
Xbox mission initialization, and the first 90 rendered game frames.
The same native title configuration used the fixed stock PC upper
draw-distance targets (16 near, 24 far), with original view selection
and mission exceptions intact. Audio was disabled.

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
| Gerrard V (4) | 41.50 | 48.86 | 49.69 | 49.69 | 14.31 | 19.55 |
| Jade Moon (5) | 41.02 | 48.56 | 49.60 | 49.60 | 14.40 | 19.47 |
| Construction Yards (6) | 41.50 | 49.74 | 49.43 | 49.43 | 14.26 | 19.58 |
| Kile II (7) | 41.26 | 48.74 | 48.58 | 48.58 | 15.26 | 19.50 |
| Kessel mission 1 (8) | 40.86 | 48.59 | 49.37 | 49.37 | 14.63 | 19.38 |
| Kessel mission 2 (9) | 41.89 | 50.00 | 49.29 | 49.29 | 14.00 | 19.85 |
| Taloraan (10) | 40.41 | 46.34 | 47.82 | 47.82 | 16.18 | 18.73 |
| Fest (11) | 41.32 | 49.43 | 50.27 | 50.27 | 13.73 | 19.84 |
| Chandrila (12) | 41.42 | 49.34 | 49.71 | 49.71 | 14.29 | 19.69 |
| Sullust (13) | 41.64 | 49.00 | 50.07 | 50.07 | 13.93 | 19.71 |
| Moff Seerdon (14) | 40.57 | 47.68 | 48.54 | 48.54 | 15.46 | 19.53 |
| Calamari (15) | 41.27 | 48.32 | 47.85 | 47.85 | 15.68 | 19.55 |

Each mission had 90 successful per-frame kernel statistics samples
(1,440 across all sixteen routes). The lowest sampled free value
includes the immediate pre-/post-initialization samples as well as the
flight minimum. Each distinct actual mission ID 0–15 was verified,
including the two missions sharing the Kessel label. All sixteen had
a verified guest frame-90 receipt and normal emulator QMP quit.
The Kessel mission 1 shell supervisor exited with a wrapper error
after the emulator's verified clean quit; the independent raw QMP and
guest receipt verification passed. The original Gerrard V attempt
was disabled by a malformed controller test record; the corrected
ordinary input replay reached the mission and passed. A separate
host-side replay syntax checker now rejects that malformed record.

Fest had the smallest measured headroom in this sweep: 13.73 MiB
free (50.27 MiB used). Sullust was next at 13.93 MiB free.
Kessel mission 2's minimum was immediately after initialization,
not during the sampled flight.

These are early-flight and boundary snapshots, not whole-level peak
estimates. Unobserved transient allocation peaks, audio allocations,
heavy sustained combat, and bonus missions are not established by
this sample. GSYS requested bytes are a separate internal allocator
measurement, not additional physical RAM to add to the total.
The diagnostic observers, original game data and raw logs remain private.

## Guest-clock early-flight rate

The same R98 native title logs include the Xbox `GetTickCount()`
timestamp immediately after each observed completed frame. The rate
below is 89 frame intervals divided by elapsed guest-clock seconds
from frame 1 to frame 90. This measures the instrumented Xemu guest,
not host-wall FPS, full-mission performance, or physical Xbox performance.

| Mission | Elapsed milliseconds | Frames/s |
|---|---:|---:|
| Mos Eisley | 8450 | 10.53 |
| Barkhesh | 8537 | 10.43 |
| Nonnah | 6724 | 13.24 |
| Corellia | 11120 | 8.00 |
| Gerrard V | 12772 | 6.97 |
| Jade Moon | 10295 | 8.64 |
| Construction Yards | 8824 | 10.09 |
| Kile II | 6773 | 13.14 |
| Kessel mission 1 | 11847 | 7.51 |
| Kessel mission 2 | 6590 | 13.51 |
| Taloraan | 6824 | 13.04 |
| Fest | 11873 | 7.50 |
| Chandrila | 12234 | 7.27 |
| Sullust | 7561 | 11.77 |
| Moff Seerdon | 13305 | 6.69 |
| Calamari | 14713 | 6.05 |

The aggregate is 8.99 frames/s (1,424 measured intervals over
158.442 guest-clock seconds); the arithmetic mean of the sixteen
mission rates is 9.65 frames/s. Audio was disabled, maximum stock
PC distance was enabled, and the read-only RAM observer was active.
No comparison against an uninstrumented build or another host is
established by these measurements.

## Fest extended flight

A separate cold boot reused the same instrumented XBE, stock maximum
draw distance, silent configuration and ordinary neutral flight plan,
extending the terminal gate from frame 90 to 300. All 300 kernel
memory samples succeeded and the actual guest receipt and normal
QMP quit were verified.

| Used before initialization | Used after initialization | Peak sampled flight used | Lowest sampled free | Frame 300 GSYS requested |
|---:|---:|---:|---:|---:|
| 41.32 MiB | 49.43 MiB | 50.66 MiB | 13.34 MiB | 19.92 MiB |

The frame 1–90 guest-clock rate was 7.20 FPS in this repeat; frame
1–300 was 7.68 FPS (299 intervals over 38.925 seconds). The extra
flight exposed approximately 0.39 MiB more peak usage than the first
90-frame Fest run. This is still a limited, neutral-controller flight
sample; it is not a full-combat memory or performance guarantee.
