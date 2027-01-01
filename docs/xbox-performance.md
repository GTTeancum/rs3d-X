# Original Xbox renderer performance

**Acceptance target (2027-01-01):** native 1280×720 on stock 64 MiB,
sustained 30+ FPS during heavy scenes, with estimated 40+ FPS design
headroom. Keep the maximum stock PC draw distance and original game
semantics. Earlier 640×480 guest rates are comparative development
measurements, not physical hardware estimates or release readiness.

## R100/R101: enable the validated clipping and submission improvements

The default native NXDK build enables four previously optional renderer
optimizations. These remove redundant checked work rather than reducing
view distance, changing the original game simulation, disabling effects,
or changing the framebuffer resolution:

- `RS3D_NV2A_INLINE_FINITE_BITS=1`: alias-safe inline binary32 classification.
- `RS3D_NV2A_COMMON_PLANE_STOP=1`: stop a common-plane intersection once zero.
- `RS3D_NV2A_SKIP_EMPTY_PLANES=1`: conservatively avoid provably empty clipping passes.
- `RS3D_NV2A_LEAN_PREFLIGHT=1`: reduce redundant preflight work while retaining validation.

Each option can individually be restored to the preceding reference
path by setting its environment variable to 0. The existing stock PC
maximum distance targets remain enabled; original dithering, shared shell
scratch, palette storage, and other unrelated options remain unchanged.

### Real guest comparisons

R100 built the same native source twice on the pinned NXDK toolchain
with all existing defaults unchanged except these four switches.
Both arms used the same scripted ordinary N64 frontend and neutral
Fest route, stock 64 MiB Xemu, silent configuration, maximum stock PC
draw distance, and identical RAM/profile instrumentation. Each arm
was tested twice, reversing the order for the repeat. All four actual
guests completed 300 measured gameplay frames, had no failed memory
queries, and quit normally through QMP.

| Route run | Prior renderer FPS | Candidate FPS | Prior minimum free RAM | Candidate minimum free RAM |
|---|---:|---:|---:|---:|
| Fest, initial pair | 7.68 | 12.65 | 13.38 MiB | 13.25 MiB |
| Fest, reversed order pair | 6.98 | 11.56 | 13.36 MiB | 13.37 MiB |

FPS uses 299 intervals between observed completed frames 1 and 300
on the guest GetTickCount clock. Both comparisons showed a roughly
65% increase, but do not constitute perfectly matched geometry or
physical hardware benchmarks. Time-based simulation produces different
instantaneous scenes and texture histories.

Eight complete middle 30-flip mission windows per run (excluding the
first and last boundary windows) provide further context:

| Pair | Prior input triangles | Candidate input triangles | Prior packets | Candidate packets | Prior submit ms | Candidate submit ms | Prior total ms | Candidate total ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Initial | 919,882 | 915,954 | 101,552 | 101,397 | 16,595 | 6,962 | 31,420 | 19,111 |
| Reversed | 920,594 | 917,069 | 101,614 | 101,358 | 17,956 | 7,451 | 34,628 | 20,791 |

The similar triangle and packet totals, repeat in opposite order,
and repeated submission reductions support enabling the combined
path; the source state and texture history were not identical, so
individual option attribution and precise controlled speedup are
not claimed. Further optimization should target remaining gathering,
submission, texture synchronization, and presentation work using
actual measured workloads, not lower visual settings.

### Regression checks

The four options individually have exact host/native component
validation in the earlier R83/R84/R87 notes. R101 ran the actual
native display-list fixture with all four options enabled together
and recovered the same exact 16-word pixel/state/terminal receipt as
the earlier validated fixture, followed by normal QMP quit. The
fresh candidate also loaded Corellia through the original frontend
and allowed craft selection and reached frame 90, completing the
ordinary steering and neutral release plan with no RAM query failures.
It observed 11.21 FPS and 14.02 MiB minimum sampled free. This is
initial gameplay regression coverage, not whole-level parity or a
universal speedup. Wider campaign performance regression continues.
The private owner images, instrumentation and raw guest logs are not
distributed.

### Calamari follow-up (R101/R102)

The former build and combined candidate completed the same ordinary
N64 frontend route, allowed V-wing selection, steering and neutral
release through frame 90 in independent stock 64 MiB guests. The
first candidate attempt was interrupted by the surrounding execution
session limit before flight, then the standalone candidate passed.

| Route | Prior FPS | Candidate FPS | Prior minimum free RAM | Candidate minimum free RAM |
|---|---:|---:|---:|---:|
| Calamari, 90 frames | 5.91 | 11.95 | 15.82 MiB | 16.19 MiB |

The rate is 89 intervals on the guest clock; all 90 memory queries
succeeded in both completed runs and both guests quit normally. The
actual scenes and texture histories were not identical. In the two
complete mission profiling windows, input triangles were 378,184 /
371,001, submission time 6,214 / 2,018 ms, and gathering 4,441 /
2,168 ms (prior / candidate). This is observational emulator evidence,
not an exact hardware performance prediction.

## R102: optional bounded push-buffer commit consolidation

With `RS3D_NV2A_PACKET_BATCH=1`, the opt-in
`RS3D_NV2A_DRAW_COMMIT=1` coalesces texture, vertex array formats and
offsets, and draw methods into one push-buffer commit when the entire
stream fits pbkit's 128-dword block limit. Large draws split at the
same logical prefix boundary, keeping all texture binds, state writes,
vertex offsets and draw segments in their original FIFO order. It
never changes texture residency or memory update synchronization.
The flag is off by default pending gameplay timing and regression.

The synthetic native draw fixture was run independently with the
switch off and on. Both actual 64 MiB Xemu guests returned exactly
identical 32-word receipts, including visible first/last markers for
3,000 and 4,095 vertices, a linear texture update, a small subsequent
draw, clipping/state checks, and a full 640x480 framebuffer hash of
`0x90cfccb5`. The fixture covers both sides of the packet budget and
normal QMP shutdown. This is exact fixture parity, not a claimed FPS
improvement or whole-game parity.

### R102/R104 title results

Both optional commit-consolidation runs completed the same ordinary
Fest route through 300 actual gameplay frames, with zero failed RAM
queries and normal QMP exit. A fresh intervening reference run (four
previously enabled optimizations, commit consolidation off) reached
12.45 FPS with 13.25 MiB minimum sampled free RAM. The optional path
reached 13.44 FPS (13.40 MiB free) and then 12.53 FPS (13.24 MiB free).
The observed difference is modest and varies by run; the option
remains off pending stronger evidence and broader regression.

## R103/R104: optional exact CPU render-key comparison

`RS3D_NV2A_DRAW_KEY_EQUAL=1` keeps the existing byte-for-byte render
run boundary in the native display-list executor. Its 88-byte key
prefix previously called the pinned PDCLib's byte-at-a-time
`memcmp` for each polygon. The optional equality-only helper loads
alias-safe 32-bit words in bounded groups, including every padding
byte and floating-point representation. It never reads beyond the
prefix or changes the draw ordering. The native object confirms the
comparison in `Reserve` is now inline; unrelated comparisons remain.

The donor-free host diagnostic (compile with
`cc -std=c11 -O2 -fsanitize=undefined -Isrc tests/xbox/draw_key_equal_fixture.c -o /tmp/draw_key_equal && /tmp/draw_key_equal`)
passed 136,224 equality/mutation cases across all lengths 0–128 and
16 alignment pairs. A genuine native display-list run returned the
same exact 16-word state/pixel receipt as the previously validated
fixture, and quit normally through QMP.

The first actual standalone key-comparison Fest run completed all
300 flight frames at 13.55 FPS with 13.23 MiB minimum sampled free
RAM; commit consolidation was off. Comparing nine complete profiling
windows strictly within flight, reference/candidate input triangles
were 1,028,050 / 1,041,927 and packet counts 111,444 / 112,930;
CPU gathering fell from 11,321 to 6,850 ms, while total spans were
21,870 / 19,856 ms. Similar, not identical, real workloads show a
promising decrease in gather overhead. The option remains off until
repeat measurement and regression; hardware FPS is not inferred.

### Key comparison repeat (R105)

A second Fest run with only the new key comparison enabled again
completed 300 frames and all RAM queries, with normal QMP exit:
13.49 FPS and 13.18 MiB minimum sampled free RAM. The nine complete
flight windows contained 1,050,462 input triangles and 115,344
packets, with 6,514 ms gathering versus the prior reference's
11,321 ms. It again indicates lower CPU overhead despite varying
scenes. Broader craft/mission regression is underway before changing
its default.

## R105: optional first-fill texture synchronization optimization

`RS3D_NV2A_FRESH_TEXTURE_UPLOAD=1` only allows an initial full upload
to the exact newly allocated, not-yet-submitted texture backing to
avoid draining unrelated pending GPU work. The allocation witness
matches the owning descriptor, backing, dimensions, pitch and layout;
every accepted draw, explicit fence, other update or free revokes it.
Every exposed, reused, aliased or partial texture update retains the
original fence and memory-store ordering. The fresh path never resets
the vertex arena. The option remains off by default.

The donor-free host order diagnostic covers four configurations (off/on
and scalar/Morton), each with 58 checks, 20 uploads, nine delayed
reads and 14 guarded frees. On the candidate, five qualified first
fills avoided their own fences; the total drain count fell from 36
to 32, because one arena wrap fence occurred later. Both real native
texture fixture guests (off/on) returned identical 16-word receipts,
including 8,320 current and 8,320 presented pixel observations and 160
guards in each surface. Both completed a normal QMP quit. This directly
checks the visibility and ordering contract. A new optional detail
profile counter distinguishes first-fill and fenced uploads; actual
flight timing and regression are pending, not inferred from the
number of elided fences.

### R106 enables the render-key comparison by default

The key-only candidate additionally completed the ordinary Corellia
frontend, allowed snowspeeder selection, steering and neutral release
through frame 90. Observed guest-clock rate was 12.91 FPS, with 14.01 MiB
minimum sampled free RAM, all 90 memory queries successful and normal
QMP exit. Together with the two Fest repeats and exact native display
fixture, this supports enabling `RS3D_NV2A_DRAW_KEY_EQUAL` by default.
Set it to 0 to restore the original byte comparison. No maximum
view-distance, gameplay or framebuffer setting changed. This is not
an assurance that every mission, scenario or hardware configuration
has been validated with the new default.

## R106/R107: optional gather arithmetic paths

The following independent NXDK options are available but remain off
until ordinary title measurements/regression:

- `RS3D_NV2A_GATHER_CLIP_SIGN=1`: read IEEE binary32 sign for normals
  and signed zeros, retaining the original exceptional-value FXAM
  path for denormals, infinity and NaN. The classification decision
  is identical; discarded normal-value x87 condition codes are not
  claimed to match.
- `RS3D_NV2A_GATHER_TERRAIN_COLOR=1`: use the pinned x87 conversion
  directly, maintaining the exact conversion, rounding mode, order of
  all four channel evaluations and separate byte stores.
- `RS3D_NV2A_GATHER_CLIP4=1`: use the pinned scalar SSE clip matrix
  instruction/evaluation order across four SSE1 lanes. Small batches,
  unmasked MXCSR exceptions, and view-matrix work keep the unmodified
  scalar path. Destination stores are unaligned-safe; no new heap
  allocation or geometry reduction occurs.

Host differential fixtures cover 12,288 sign and 15,448 four-channel
terrain cases, all x87 modes and exceptional inputs; the clip4 fixture
covers 8,192 synthetic matrices and 32,768 components, including rounding,
FTZ and NaN payloads. The compiled NXDK scalar fallback was compared with
original code and retained the normalized instruction/relocation sequence.
Both real native donor-free guest tests completed with exact expected
receipts and normal QMP quit. These primitive-level tests establish the
specified arithmetic results only; no claim of gameplay FPS improvement
or complete image parity is made for the new options.

### R106 first-fill gameplay result

The optional first-fill path completed 300 actual Fest frames, all
RAM queries and normal QMP exit. In nine complete in-flight windows
its fresh/fenced counts were 365/60, and all 124 log windows reconciled
with the upload totals. Reference/candidate upload counts were 375/425,
with upload-wait time 3,254/421 ms and copy time 51/29 ms. Actual guest
FPS was 12.45/12.59, with 13.22 MiB minimum sampled free for the
candidate. The fence wait reduction is substantial, but overall FPS
is nearly unchanged and workloads are not identical. Keep the option
off by default until a stronger aggregate result is available.

### R107 integrated gather result

The three optional gather arithmetic paths also passed the real native
display-list fixture together with the enabled key comparison and four
previous default options: exact prior 16-word state/pixel receipt,
normal QMP exit. The actual Fest title completed 300 frames, all RAM
queries and normal QMP exit at 12.91 FPS / 13.29 MiB minimum sampled
free. This did not improve on the key-only 13.49–13.55 FPS runs, so
all three gather switches remain optional. No per-switch or physical
hardware speed conclusion is drawn.

## R109: optional texture preparation and dimension arithmetic

Three independent native options remain off by default:

- `RS3D_NV2A_BORROW_RGBA=1`: valid plain non-keyed level-zero RGBA
  storage can be borrowed through the existing synchronous native
  update, avoiding a needless temporary allocation/copy/free. The
  native provider owns and frees only owned buffers; keyed material,
  mip conversion and invalid input remain on the original paths.
- `RS3D_NV2A_PALETTE_LUT=1`: bounded exact RGB-triplet lookup
  conversion, preserving the original indexed color/alpha, rotation,
  mip and end-of-buffer behavior.
- `RS3D_NV2A_TEXTURE_DIM_BSR=1`: exact integer floor-log2 for the
  native texture packet's dimensions, including zero and non-power
  inputs. The pinned Pentium III object emits BSR, not newer CPU
  instructions. Every packet word and physical-address lookup is
  retained; no texture residency or GPU fence is changed.

Host material tests passed 378 combinations and 1,053 mip uploads
for each palette storage layout and all four switch combinations,
with exact bytes; 42 plain uploads avoided temporary allocations.
Guarded and provider tests include actual palette rotation, page-end
inputs and 13 validation/OOM/rejection cases. The dimension fixture
matched 131,171 integers and 15,384 texture packets (276,832 method
words and 30,752 physical lookups). Both native control and combined
candidate (these three options plus fresh-fill) contained the expected
compiled paths and completed the actual native texture-order fixture
with identical prior 16-word receipts, including 8,320 current and
8,320 presented pixels and 160 guards each. Both quit normally.
Actual flight timing for the combined texture path is pending.

### R109 combined texture title result

With all five enabled defaults and the four texture options selected,
the candidate completed 300 real Fest frames, all 300 RAM queries and
normal QMP exit: 12.91 FPS, 13.27 MiB minimum sampled free. Nine complete
flight windows recorded 441 fresh and 54 fenced uploads, 346 ms of
upload wait and 42 ms copying. All 132 windows reconciled upload
counts. The key-only reference runs achieved 13.49–13.55 FPS, with
2,170–2,366 ms of upload wait across nine windows. Actual workloads
varied. Despite reduced upload waiting, total FPS did not improve;
all four texture options remain optional.

## R110: optional native queue copies and texture method writer

- `RS3D_NV2A_GATHER_TL_CARRY=1`: keep only the TL fields that are not
  already replaced by clip coordinates, texture UV or flat color in
  the same polygon gathering path. No arithmetic, draw order, culling,
  texture or fog values change.
- `RS3D_NV2A_GATHER_WIDE_TL_COPY=1`: the exact 32-byte native TL
  payload is moved with unaligned SSE1 loads/stores, preserving the
  following row field and 36-byte queue stride; other layouts are
  unchanged.
- `RS3D_NV2A_TEXTURE_PUSH_DIRECT=1`: a texture-only adapter calls the
  pinned pbkit validator directly instead of two redundant wrapper
  frames. The actual validation, debug limit, ordered method words,
  payload store, physical lookup and push-buffer commit remain.

The carry host renderer oracle matched 4,910,572 bytes across 512
synthetic frames, 52,146 queued vertices and 7,933 ordered keys;
wide-copy parity matched 10,873,848 bytes across 4,096 synthetic
frames, including 140,217 vertices and 19,215 keys. Raw fixtures
covered 8,192 carried corners and 4,224 overlapping/aligned copy
cases plus full-row guards. The actual compiled texture writer matched
12,600 paired release packets, 184,800 method dwords, and the debug
validator's 9,000 intentional cursor/begin/overflow stops for each
BSR switch state. Disabled native objects remained equivalent apart
from normal timestamp differences.

All four real donor-free Xemu fixtures completed: raw carry and wide
exact expected receipts, integrated display-list fixture identical
to the earlier 16-word pixel/state receipt, and texture-order fixture
identical to the previous 16-word receipt (8,320 + 8,320 sampled
pixels with guards). All quit normally. The three new options remain
default off pending actual title timing. No whole-game or hardware
performance claim is made from these component tests.

### R110 native group title result

The three optional queue/method paths together completed 300 ordinary
Fest gameplay frames, all RAM queries and normal QMP exit at 13.14 FPS
and 13.07 MiB minimum sampled free. This did not improve on the previous
key-only 13.49–13.55 FPS observations. All three options remain off.

## R111: passive presentation phases and guarded pacing experiment

`RS3D_NV2A_PRESENT_PHASES=1` measures six CPU-observed phases inside the
authored `modern_Flip` display operation without changing any waits,
queue, buffers, or rendering. The optional observer is off by default.
Its 300-frame ordinary Fest run completed at 13.45 guest FPS, with
13.42 MiB minimum sampled free and normal QMP exit. Nine complete
in-flight windows (270 authored flips) had exactly 30 begin/copy/queue
operations per window and no queue retries. The guest tick-clock gross
show interval was 5,828 of 19,711 ms (29.6%). The QPC-derived phase clock
reported 8,660 ms total, so the two clocks must not be substituted for
one another. Within that single QPC phase total:

| Phase | Share |
|---|---:|
| Post-copy GPU fence | 54.0% |
| Pre-display VBL pacing | 28.8% |
| Initial GPU fence | 8.3% |
| Target setup/reset | 6.5% |
| Present queue | 1.8% |
| CPU quad submission | 0.65% |

Verify matched epochs with `python3 tests/xbox/verify-present-phases.py`
using a canonical guest log and the inclusive complete-window tick
bounds. The profile establishes the larger display bottleneck, not GPU
execution time or physical hardware FPS.

`RS3D_NV2A_PRESENT_CREDIT=1` is an independent, default-off experiment.
It only credits an already observed real blank when the immediately
preceding successful present has actually been selected for scanout by
a later real blank and the next target is a distinct qualified free
buffer. Sequence/ownership checks reject stale addresses, ambiguous
reuse, wrap, unknown or first presentations; generic paths keep the
original wait. All GPU fences, original copy, FIFO enqueue, queue-full
retry and actual scanout remain. The host state-machine proof covered
81,920 independent FIFO histories, 10,389 valid positive credits and
1,296 modeled full-queue retries. Two real native scanout fixture guests
produced and visibly selected 12 distinct generations in order,
verified 3,648 current, 3,648 actually displayed and 3,344 held-front
sample pixels, rotated all three physical buffers, and quit normally.
The candidate recorded three real waits and nine credits. This is
positive native correctness evidence; actual title timing is pending.

## R112: optional terrain key reuse and deferred clip color

- `RS3D_NV2A_GATHER_TERRAIN_KEY=1`: within a qualified native terrain
  draw, cache only the exact byte/integer base render key, per admitted
  cull class. The original per-polygon floating-point, depth, view,
  fog, shiny, shadow and other decisions, triangle sorting, visibility,
  allocation behavior and ordered queue operations remain. The host
  differential compared 18,634,244 bytes in each dither configuration,
  1,092 patches, 57,780 nodes and 191,616 vertices, including allocation
  failures. Eligible key construction fell from 27,900 to 942 with
  4,536 fallback calls unchanged. A real native synthetic DLOP_HEIGHTMAP
  fixture exercised both render paths, reduced 72 constructions to
  three, and matched every one of 307,200 presented pixels (76,800
  foreground and 230,400 background), with the same frame hash and
  normal exit. No ordinary-game cache hit count or speed is claimed.
- `RS3D_NV2A_DEFER_CLIP_COLOR=1`: postpone only the exact packed-color
  to float corner conversions until the actual clipping fallback. The
  packed inside path already reads the original color. All reference,
  screen, fallback, fog/alpha and plane operations remain. Host and
  real native differential matched all 16,384 cases including
  256 screen, 4,006 inside, 8,664 fallback (2,003 empty), 3,458 refused,
  all six plane masks and eight RC/FTZ combinations, 63,057 output
  vertices with exact state and terminal receipt. Normal QMP exit.

Both geometry changes initially remained off; see the R115 default decision below.

### R112 guarded pacing actual title result

The guarded path completed 300 actual Fest frames and all RAM queries,
normal QMP exit, 13.09 MiB minimum sampled free. Its full-route rate
was 12.47 FPS versus passive 13.45, but their original mission modes
differed at the final frame, so this is not a matched performance
comparison. Even the same initial mode-0 frame 1–270 interval gave
12.24 versus 13.39 FPS, with different gameplay histories. All nine
complete flight windows recorded 270 original waits and **zero**
credits (eight fully mode-0 windows also had zero). The 94 positive
credits in the complete log occurred in the first five menu windows.
The native scanout correctness result remains valid; the ordinary
flight did not use the fast path. Do not loosen the gate without
further evidence. Leave it off by default.

### R113 actual geometry-group result

With terrain key reuse and deferred clip color both enabled, earlier
five defaults retained and other options off, the actual 300-frame
Fest run completed mode 0 at 16.69 FPS, 13.22 MiB minimum sampled
free, all RAM queries and normal QMP exit. In nine complete within-
flight windows CPU gathering was 3,072 ms for 3,033,648 vertices
(101.26 ms per 100,000). Key-only reference runs recorded 6,850/6,514
ms for 3,125,781/3,151,386 vertices (219.15/206.70 ms per 100,000).
Ordinary scenes and timing differ, so this is one promising grouped
observation, not individual causation. The combined native actual
terrain fixture also exactly matched the prior 307,200-pixel receipt.
Repeat and wider mission regression are recorded in R115 below.

## R114: optional immutable run finite validation

`RS3D_NV2A_CLIP_RUN_FINITE=1` allows the private submission loop to
reuse only successful, pure integer finite validation of immutable
draw constants within the current run, after the resolver. The
witness is revoked at every overflow flush and failed or screen call;
standalone clipping still fully validates, and all per-vertex checks,
actual clipping and first-failure ordering remain.

The host differential with deferred color both off and on matched 61
ordinary cases (206,475 ordered TL vertices and 852 packets), 84
resolver/overflow mutation cases (393,216 vertices, 132 packets, 48
actual refusals), all 84 FP-status pairs and 36 direct API repeats.
Of 194,508 validation gates, 994 actual checks remained and 193,514
previously successful validations were reused. The actual native
same-image differential returned the same precise 16-word receipt
and exited normally. Disabled and unsupported arithmetic/reference
configurations retain the original emitted code. The new option is
off pending ordinary title measurements.

## R114: optional final-show 2D transfer

`RS3D_NV2A_FINAL_SHOW_BLIT=1` replaces only a qualified authored
`modern_Flip` final picture transfer with a stock A8R8G8B8 SRCCOPY.
The actual 640x480, 2,560-byte pitch, owned nonoverlapping source and
fresh physical backbuffer are required; unexpected layouts, allocation
aliases, prior drawing or unsupported mode use the original quad.
Shell, mode entry and repaint continue using the quad. The transfer
uses the pinned pbkit source aperture and rebased destination DMA11,
with the destination offset zero; all actual GPU fences, queue,
scanout, readback and lifetime ordering remain. The option is off.

Source qualification covered 6,877 independent range/mode/alias
cases (70 allowed) and 11 exact 21-word method streams; default-off
native code is equivalent apart from timestamp. Both real native
exhaustive fixture guests completed 12 actual CRT-selected images
across all three backs. The candidate used four actual native blits,
two deliberate quad fallbacks and six ordinary reference quad copies.
All six full 307,200-pixel reference/test current and displayed images,
source, previous scanout, opposite-picture guards and subsequent 3D
texture reads matched in all four channels. The fixture also verifies
two deliberate stale CPU-visible decoys followed by GPU-only redraws
(614,400 decoy pixels), with no intervening source read before the
final transfer, in both builds. All 16-word receipts and two-word
dirty-generation receipts met the expected mode-specific counts;
normal QMP exit. Optional phase counts attribute actual blit/fallback
selection during authored flips. The Xemu GPU backend may download a
dirty surface for a 2D copy, so no speed or physical hardware parity
claim follows from the exact native fixture; ordinary title timing
will determine whether this path is useful.


## R115: geometry group enabled by default

The repeat Fest route completed all 300 ordinary mode-0 flight frames,
all RAM queries and normal QMP exit at 14.15 FPS with 13.30 MiB minimum
sampled free. In nine complete flight windows it gathered 3,109,368
vertices in 4,334 ms (139.39 ms per 100,000). Together with the initial
16.69 FPS and 101.26 ms per 100,000, both runs improved over the key-only
13.49–13.55 FPS and 206.70–219.15 ms per 100,000. The magnitude varied
with scene and timing; the repeat was only about 4–5% faster in frame
rate, and its normalized submit cost rose.

The separate ordinary Corellia route selected the allowed snowspeeder,
accepted steering and neutral release, and reached frame 90 in mode 0
at 13.29 FPS versus the key-only observation of 12.91 FPS. All 90 RAM
queries succeeded, with 14.00 MiB minimum free and normal QMP exit.
Two whole flight windows gathered 780,264 vertices in 1,205 ms (154.44
ms per 100,000), versus 755,622 in 2,002 ms (264.95 ms per 100,000).
This supports enabling both `RS3D_NV2A_GATHER_TERRAIN_KEY` and
`RS3D_NV2A_DEFER_CLIP_COLOR` by default in the native build. Either can
be independently set to 0 to restore its reference path. Maximum
stock PC draw distance, source geometry and existing gameplay behavior
are unchanged. These measurements are not a comprehensive campaign
performance benchmark or a physical Xbox frame-rate prediction.

## R115: optional unchanged clip-plane copy elimination

`RS3D_NV2A_CLIP_UNCHANGED_PLANE=1` keeps an unchanged polygon in
its current private clipping buffer when every original edge retains
its vertex and makes no intersection. It defers copying the retained
prefix until an actual excluded vertex or cut proves a changed output.
Both plane distances, the original finite and comparison operations,
capacity checks, intersection arithmetic and output order remain.
Reference mode retains the original code. This independent option
is off pending ordinary flight timing.

The ordered synthetic differential ran 18,432 cases and 58,562
planes, including 35,560 unchanged planes, 40,638 cuts, all six
plane masks, guarded output and exact FP status. Original retained
vertex copies fell from 173,970 to 56,991 (116,979 fewer 44-byte
copies). The real stock-RAM native fixture returned its exact
16-word receipt and exited normally. The host proof also passed
with the prior run-finite and deferred-color options enabled.

### R115 isolated final-show title timing

The blit-enabled 300-frame Fest title completed mode 0 at 13.19 FPS
with 13.24 MiB minimum sampled free, all RAM queries and normal exit.
This used the prior five defaults, explicitly disabled the two new
geometry defaults, and enabled the same passive phase observer as
the 13.45 FPS reference. All 270 authored transfers in the nine
complete flight windows used native blits, with no quad fallbacks
or queue retries. The ordinary KeTickCount window span was 20,427
ms, with 5,726 ms reported gross flip time; reference values were
19,711 and 5,828 ms respectively. The separate phase clock measured
5,770 of 10,033 ms (57.5%) in the end fence, versus 4,676 of 8,660 ms
(54.0%) on the reference. These distinct clocks cannot be treated as
the same absolute time base, and scenes vary. This shows no measured
overall benefit on the VM, despite all transfers qualifying and
pixel-exact fixture verification. The option remains off by default;
physical Xbox performance is not established.

## R116: optional certified private clip submission

`RS3D_NV2A_CERTIFIED_CLIP_BATCH=1` allows the serialized private
clip submitter to issue its committed CPU batch exactly once, with
no caller-supplied pointer or count. Public DrawTL still validates
every vertex. The private path relies only on successful clip
projection checks for XYZ/W; it retains UV finite checks and the
original full ordered validator for atypical depth or RHW bit
patterns. All state, texture, packet, lifetime and failure checks
remain. The pinned SSE/finite-bit configuration is required; other
configurations keep their strict reference code. Default is off.

Host and actual stock-RAM native ordered proofs matched 61 cases,
206,475 ordered vertices, 852 packets, 862 one-use and duplicate
pairs, and the two mixed overflow packets after mutation. The
same-image numeric native proof matched all 18,928 comparisons
(8,064 accepted, 10,864 refused), including 24 actual UV overflows,
eight genuine clipped zero-W reciprocals, and exact FP state.
The separate real NV2A raster proof covered seven pairs, 14 native
presentations, 4,300,800 current and 4,300,800 displayed pixel
comparisons, 268,276 matching nonbackground pixels and all eight
zero error words. Both guests returned exact PASS receipts and
normal QMP exits; no flight performance gain is yet established.

### R116 actual clip group timing

With the seven validated defaults plus run-finite, unchanged-plane
and certified private submission enabled together, the 300-frame
Fest route completed mode 0 at 13.10 FPS, minimum sampled free
13.27 MiB, all RAM queries and normal QMP exit. Nine full flight
windows processed 3,179,847 gathered vertices and 1,059,949 input
triangles, with gathering 6,529 ms and submit 8,534 ms (205.32 ms
per 100,000 gathered vertices and 805.13 ms per 100,000 input
triangles). The actual gather object is normalized byte-identical
to R113, whose two title runs observed 16.69 and 14.15 FPS and
101.26–139.39 ms per 100,000 gathered vertices. The higher gather
time is not evidence of a reverted source optimization. Different
scene histories, downstream work and VM timing variability prevent
isolated causation. No consistent improvement was established by
the additional group, so the three independent options remain off.

## R117: optional inline projected triangle copy

`RS3D_NV2A_INLINE_PROJECTED_COPY=1` uses the supported compiler's
fixed-size inline copy only after all three world projections
succeed, writing the same 96 bytes from private CPU stack staging
to the destination. It does not write GPU or WC memory or alter
the earlier projection, rejection, overlap or count ordering.
Unsupported compilers and the strict reference retain the old
copy. Default off. In an earlier genuine 30-flip flight window,
69,731 wholly-inside triangles required 6,694,176 bytes of this
copy; this establishes work coverage, not a speed prediction.

The host and native guarded differential covered 16,384 cases
and 192 overlapping cases (48 commits, 144 late refusals), with
4,054 reference size-96 calls and zero candidate calls. Native
code emits the exact 24-dword copy before publishing count 3.
The stock-RAM native guest returned its exact 16-word receipt
and normal QMP exit. Ordinary title timing is pending.

## R117: optional inline CPU scissor bytes

`RS3D_NV2A_INLINE_SCISSOR_BYTES=1` replaces only the native CPU
eight-byte scissor decode copy and byte equality in the existing
full state predicate. Unsupported compiler paths retain the old
copy and compare. All original validation, short-circuit checks,
GPU scissor writes, fence and state invalidation behavior remain.
No GPU register write or clear is elided. Default off.

Host and native CPU fixtures verified 8,192 real decoder records
(including 5,120 faults), every individual scissor bit, guarded
boundaries, alignment variations and cached state ordering. Native
target eliminates just the one relevant memcpy and one memcmp;
six unrelated draw-unit memcpy references are unchanged. A real
native raster differential covered 12 pairs and 24 presented
generations, 7,372,800 current and 7,372,800 displayed pixel
comparisons, identical method/cache counts and eight zero failure
words. All three R117 fixture guests returned exact receipts and
normal exits. Ordinary title performance is not yet established.

### R117 actual two-copy group timing

With the seven validated defaults and both inline CPU copy options,
Fest completed 300 mode-0 frames at 14.99 FPS, minimum sampled free
13.33 MiB, all RAM queries and normal QMP exit. Nine complete windows
gathered 3,121,785 vertices in 4,780 ms (153.12 ms per 100,000) and
submitted 1,040,595 input triangles in 6,771 ms (650.69 ms per 100,000).
This result is inside the two prior seven-default Fest observations
(14.15 and 16.69 FPS). The submit result is promising but not a
repeated improvement; neither copy option is enabled by default.

## R118: optional positive-normal plane predicate

`RS3D_NV2A_CLIP_NORMAL_RANGE=1` admits only strictly positive normal
binary32 distances through an integer range check. All other bit
patterns use the original literal finite and sign predicate. Reached
planes are explicitly sequenced; the native compiler must not move a
later product before an earlier rejection. The reference path stays
unchanged, and the option remains off. An earlier instrumented-only
prototype exposed a speculation discrepancy and was not accepted.

The corrected host and genuine stock-RAM native fixtures compare
ordinary uninstrumented reference and candidate bodies plus both
traced bodies. All 16,496 cases matched complete guarded output and
FP status four ways, including 112 directed cases, 48 overflow-
unmasked checks and 16 real-overflow positive controls. Direct
predicate coverage includes 114,688 words across 16 supported modes
and 254 unmasked positive-normal cases. The actual target returned
the exact 25-word receipt and normal QMP exit. Off/reference/slow
COFF controls remain identical; no title speed claim yet.

## R118: optional exact word texture initialization

`RS3D_NV2A_TEXTURE_CLEAR_WORDS=1` changes only the newly allocated
unpublished backing's aligned, nonempty dword-multiple zero fill
to forward REP STOSL on supported x86. The original fallback,
allocation extent including row padding, initialization, residency,
update and final SFENCE ordering remain. Default off. Four earlier
pure-fresh Fest windows contained 126 full swizzled allocations
and 2,008,064 actual initialized bytes.

The host extent/negative/guard differential passed 10,302 cases
per arm, including the 4 MiB maximum title allocation. The native
poisoned-allocation fixture checked all 18,756 initial bytes and
37,512 updated bytes per arm, five exact allocation layouts, ten
ordered observations and 614,400 current/displayed pixels, with
40 guard observations and eight zero failure words. Its genuine
stock-RAM guest returned the exact PASS receipt and normal QMP
exit. Flight timing is pending; no initialization was suppressed.

## R118: passive scissor demand observation

`RS3D_NV2A_SCISSOR_DEMAND=1` records cache hits and original full
raster-state writes classified by invalidation epoch, changed or
identical scissor. It retains every original GPU method, fence,
and state decision; caches and profiling must be active. Off
target code remains identical, and the enabled production
setter's method immediates and pbkit relocations were unchanged.
Independent host model covers all 64 bits and epoch boundaries.
No title demand or speed claim before an observer-only run.

## R119: passive terrain key and contiguous reserve demand

The two independent switches `RS3D_NV2A_TERRAIN_KEY_DEMAND=1` and
`RS3D_NV2A_TERRAIN_RUN_DEMAND=1` (the latter requires the former)
count the original eligible sorted patch, admission and actual
MakeKey decisions, plus successful original Fan/Reserve appends.
A same-class contiguous extension of the same original draw proves
that its complete key comparison accepted equality. Failure,
rekey, changed queue tails and patch boundaries invalidate the
observer's local witness. No allocation, key comparison, draw, or
geometry is skipped. Both switches default off.

Host control and both observers produced the exact 18,634,244-byte
ordered geometry/fault stream: 966 eligible patches, 53,244 nodes,
27,900 admitted, 942 actual key constructions, 27,541 successful
appends and 359 allocation failures. All 25,518 contiguous
candidate comparisons actually matched, with no anomaly.
Native off COFF is identical; both clock and realloc relocation
counts are unchanged. The real donor-free stock-RAM terrain
fixture requires all 69 same-cull contiguous comparisons to
extend the original run, 72 accepted target appends, no anomalies
and exactly the prior 307,200-pixel displayed frame. Its exact
receipt passed and the guest exited normally. Actual flight
demand and performance remain separate from this fixture.

### R119 actual observer-only Fest demand

The seven-default title with all three passive observers and no
additional experimental optimizations completed 300 mode-0 frames,
all RAM queries, 13.22 MiB minimum sampled free and normal QMP exit.
The following counts are reconciled against nine whole 30-flip
windows contained within the actual frame 1–300 interval, not
menu or terminal partial windows:

- Terrain: 54,190 eligible sorted patches, 1,034,234 nodes,
  844,857 admitted and 67,064 actual base key constructions.
  No allocation failures. There were 91,083 new and 753,774
  extended draw runs; all 751,515 contiguous same-cull successful
  candidates truly extended an equal original key, with zero
  differences or accounting anomalies.
- Scissor: 115,897 native draws, 65,811 full raster-state setter
  calls, 50,086 full cache hits. Of these raster setter calls,
  64,731 (98.359%) used the same eight-byte scissor as the valid
  preceding state, 540 changed it, and 540 were the first after a
  target begin. Zero unknown or blit epochs. This corresponds
  to 2,200,854 repeated FIFO dwords in the complete flight windows
  (34 dwords per original unchanged-scissor setter group).

These are actual demand counts, not a measured speedup. The
observers skip no comparisons, writes, draws or allocations.

### R120 normal-range and word-clear actual title timing

The seven-default title with these two optional changes enabled
completed 300 mode-0 Fest frames at 14.10 FPS, minimum sampled free
13.44 MiB, all memory queries and normal QMP exit. This is within
or slightly below the prior 14.15–16.69 FPS range, not a repeated
speedup. Both independent switches remain off by default.

## R120: optional exact fixed-size draw-key comparison

`RS3D_NV2A_DRAW_KEY_EQUAL88=1` only replaces the native Reserve
88-byte key comparison in the existing draw-key equality path.
The five unaligned SSE1-sized XOR/OR folds and final two scalar
words retain the exact 16/32/48/64/80/84/88 early read boundaries
and equality semantics. No allocator decision, vertex, draw or
floating-point comparison is skipped. Default off.

Host and stock-RAM native comparison fixtures passed 180,224
single-bit/alignment probes, guarded boundaries and seven
early-stop thresholds with exact FP status. The host real-producer
differential preserved 18,634,244 bytes of ordered geometry and
allocator fault behavior. The stock/off native object was
byte-identical; the candidate executes 73 instead of 125 static
instructions on the actual equal-key branch. The genuine native
fixture returned its exact 17-word receipt, including queried
page protections, and normal QMP exit. The observer's measured
751,515 equal contiguous terrain reservations establishes demand,
not a performance prediction. Ordinary title timing is pending.

## R120: optional authored-only deferred CPU presentation fence

`RS3D_NV2A_DEFER_AUTHORED_PRESENT=1` moves the immediate CPU drain
after the existing authored final quad to its first real dependency.
The existing GPU idle, callback and SDK VBlank/queue operations
remain. It requires the pinned read-only SDK receipt wrapper,
generated outside the SDK, and uses a separate CPU resource ticket
and display ticket, with at most one asynchronous callback
outstanding. Only a real published producer cursor/slot grants
callback admission, and real DPC plus CRT evidence grants
physical retirement. New target/arena reuse, readbacks,
texture writes/free, gamma, mode, shutdown and original HAL scope
retain the necessary drain. Debug/foreign takeover can disable the
experiment and hand back to stock only after explicit
callback and safe distinct/free destination evidence. Synchronous
shell/repaint and the original queue remain strict. No timeout
is treated as completion. Default off.

The read-only SDK-ring diagnostic passed nine real callback
admissions and retirements, including three debug-held queued
frames, one failed fourth attempt, two real VBlanks without
retirement, 2,764,800 current and 2,150,400 selected pixel
observations, eight zero failure words, and normal exit. Existing
SDK IRQ/DPC/GPU methods were unchanged. The separate actual
authored lease fixture returned all seven times with live
vertex data before the real callback had matched; all seven
callback admissions were later established at a real dependency.
Six had positive retirement and one used the explicit debug
handoff. It preserved current/displayed pixels, update/free and
empty-DL/scope checks, all eight zero failure words and normal
guest exit. This proves the deferred ownership contract in the
fixture, not CPU overlap benefit or a hardware FPS gain.
Ordinary title timing follows.

### R121 first actual deferred-only Fest observation

At stock memory and the seven prior defaults, the deferred-only
title passed 300 actual mode-0 frames at 18.34 FPS, minimum
sampled free 13.24 MiB, all RAM queries and normal QMP exit.
Nine complete 30-flip intervals recorded **270 of 270** authored
fast presentations; in every case the real completion callback
had not published at the post-enqueue sample. There were 270
subsequent actual drains, 270 matched callback admissions and
270 positive retirements, with zero sync fallbacks, handoffs,
pauses or scope-end drains in those intervals.

The complete nine flight windows spanned 14,351 guest-clock ms,
with 2,446 ms in modern_Flip. Some drain time is now recorded at
later dependencies, making flip timing alone unsuitable for a
speed claim. Total authored frame rate was above the earlier
seven-default 14.15–16.69 FPS observations. This is promising
but remains a single title trial; repeat and another craft/level
regression are needed before changing defaults.

## R121: optional redundant scissor register group reuse

`RS3D_NV2A_REUSE_RASTER_SCISSOR=1` may omit only the original final
17 clip-window methods from a full raster setter when its
previously valid cached scissor matches all eight bytes exactly.
Every other state method, shader, fence, texture binding, and
packet end remains. First writes, changed windows, target/reset
and alternate 2D invalidation retain the full group. The option
requires the original state cache and is off by default.

Host tests matched 124,416 original setter pairs with and
without dither, each differing scissor byte and invalid-cache
case. The default-off native object is identical to the prior
one and the no-cache path is inert. Actual native stock-RAM
reference and candidate fixture checked 30 distinct physical
scanouts, 510 actual window latch values, 9,216,000 current
and 9,216,000 selected pixel comparisons. Thirty-five eligible
groups removed exactly 1,190 FIFO dwords; all 2,020 remaining
payload dwords stayed identical. Both first writes after actual
alternate blits remained complete. All eight failure words were
zero and the guest exited normally. With actual Fest demand
98.359% identical scissor among full raster setters, the next
ordinary title test will measure benefit. Not enabled yet.

### R122 actual deferred repeat and cross-mission regression

The repeat of the exact R121 Fest image also completed all 300
mode-0 frames and memory queries with normal exit, but observed
13.75 FPS and 13.38 MiB minimum sampled free. The same nine
complete flight windows again had 270 fast/early submissions,
270 matched callback admissions/drains/positive retirements, and
zero sync fallbacks, handoffs, pauses or scope-end drains. Whole
profile time was 19,411 ms; summed flip was 2,438 ms, close to
2,446 ms in the first run, but submit increased to 9,729 ms.
The first and repeat complete-window positive CRTC retirement
cadences were respectively 270/14.351 and 270/19.411 guest
seconds (18.81 and 13.91 per second). The boundaries each had
exactly one outstanding observation, without queue growth. This
does not establish an exact final-frame scanout or display
latency.

The same native image completed normal Corellia frontend,
snowspeeder selection, steering/release and frame 90 at 14.04 FPS,
all 90 memory queries, 14.00 MiB minimum free and normal QMP exit.
Both complete flight windows had 60 total fast/early, admitted,
drained and positively retired presentations, no fallbacks,
handoff, pause or scope-end drains; actual retirement cadence
60/4.199 guest seconds (14.29 per second). The prior seven-default
Corellia observation was 13.29 FPS.

The deferred ownership behavior is confirmed across both
routes. The first 18.34 FPS Fest speedup was not repeated, so
no consistent whole-title improvement is established and the
option remains off by default. No physical Xbox FPS prediction
follows from these software-emulated guest-clock observations.

### R123 scissor-only actual title observation

With the seven prior defaults and only scissor reuse enabled,
Fest completed 300 mode-0 frames at 14.33 FPS, minimum sampled
free 13.28 MiB, all RAM queries and normal QMP exit. Nine complete
windows recorded 1,030,815 input triangles, 116,544 packets and
7,643 ms submission (741.45 ms per 100,000 input triangles).
This is within earlier seven-default flight timing variability,
despite exact native command/pixel proof and measured repetition
demand. The option remains off. A matched same-image workload
is being prepared to isolate the packet cost from scene and
whole-emulator timing variance.

## R123: optional compact native UV vertex layout

`RS3D_NV2A_COMPACT_NATIVE_UV=1` uses the actual packed layout
with a two-component float fetch for attr9, preserving U/V
arithmetic and the production shader. The existing component
defaults supply +0 and 1 for the other lanes; packed stride
falls from 40 to 32 bytes, arena capacity remains 16,380
vertices and offsets derive from the actual layout. Nonpacked
and default-off paths retain their original output.

The host packing differential covered 3,776 vertices and
30,208 exact payload dwords in 16 FP control modes including
exception flags. Native off/nonpacked control code was
unchanged. The donor-free actual native fixture used a separate
inspection shader only to distinguish deliberately poisoned F4
from fresh and cached F2 attribute defaults; it restored the
original production VS for nine original-shader current/scanout
pairs across projective swizzled/linear, filtering/fog and real
arena rollover. All 5,529,600 current and 5,529,600 selected
pixel observations, 80 format words, 116 offsets, two real
rollovers, and the raw packing control passed. The extra
eight error words were zero, exact receipt and normal QMP exit.
The pinned emulator latch source independently initializes
the unused lanes to +0/1. This establishes guest equivalence,
not a silicon performance guarantee. Default off pending
title or distinct matched-work timing.

## R123: passive original terrain sort-walk demand

`RS3D_NV2A_TERRAIN_SORT_DEMAND=1` records the existing list-walk
comparisons/hops, direction, maximum and histogram without adding
a floating comparison or changing insertion, culling or geometry.
The host oracle independently reconstructs original insertion
order from final link topology: all 57,780 nodes across 1,092
synthetic patches matched, 179,571 actual hops and 202,230
comparisons, maximum 128, all nine bins, separate capacity,
unordered and signed-zero stress controls. The existing
18,634,244-byte geometry/fault stream was identical; target
off code and clock relocation counts unchanged.

The stock-RAM real synthetic terrain fixture verified both
direct and cached paths for two patches with 72 actual nodes,
31 forward and 39 backward walks, 70 comparisons/hops, peak
one, zero/interior/overflow accounting, and the exact existing
307,200-pixel native receipt with normal exit. This is not
actual mission walk demand. The observer remains off by default.

### R124 fixed-88 title and calibration observation

The fixed-88-only Fest title completed all 300 mode-0 frames,
all memory queries and normal QMP exit at 14.00 FPS, minimum
sampled free 13.41 MiB. Nine complete flight windows reported
1,059,688 input triangles and 8,087 ms submit time. Gathering
processed 3,179,064 vertices in 6,633 ms. The result does not
establish improved whole-title timing over the prior
seven-default observations; the option remains off.

A donor-free same-image key comparison timing experiment
explicitly rejected its clock calibration in the guest: the
QPC interval scaled to 127.33 ms at its reported frequency,
while the independent interrupt-clock interval was 81 ms.
It returned a real failure receipt before collecting the
timing samples. This is not a comparison-speed result.
A revised benchmark must record both clock domains separately
rather than silently relaxing this gate.

## R124: matched scissor workload diagnostic

A separate synthetic matched-work image exercises the real
reference and candidate setter over identical 384-draw
workloads, counterbalanced ABBA/BAAB. It retains normal full
FIFO/GR completion, does not trace timed setter calls, and
checks full target, back and positively CRTC-selected images.
The stock-RAM native fixture passed all 20 matched frames
(6,144,000 pixels per view), 4,968 identical nonwindow words
per arm, and 7,344 versus 102 window FIFO dwords, zero failures
and normal exit. All 16 raw timing samples passed the
independent phase/order/fidelity parser.

Submission median was nominally 4.66 to 3.83 ms on the QPC
scale and 5 to 3 independent kernel-tick ms; the candidate
submitted faster in three of four matched blocks on both
clocks. Total submit plus original drain was faster in two
of four QPC blocks but only one of four kernel-tick blocks.
The separate total medians were nominal QPC 10.40 to 9.45 ms
versus independent kernel 7.5 to 8 ms. The clock domains
disagree in magnitude and total median direction. No
repeatable total cost improvement is established, and these
are not absolute latency or title FPS predictions. Scissor
reuse still defaults off.

## R124: optional exact vertex offset span

`RS3D_NV2A_OFFSET_SPAN=1` only applies when the current vertex
format is valid and the entire first vertex belongs to the
already-qualified, live contiguous vertex DMA window. It
emits the same four offset methods in their original order
and packet block, with their exact offsetof-derived bus
addresses. First-format, partial, revoked and unsupported
spans retain the four original checks and per-field kernel
lookup fallback. No format, shader, arena lifetime, texture
address or GPU state is cached or elided beyond the existing
proof. Default off.

The host checked 174,840 positive/negative/alias/edge cases;
default-off and disabled feature target code matched the
original. Actual native stock-RAM comparison verified 104
offset words against real kernel physical addresses, 16
format words, six accepted fast arms, 12 real fallback
lookups per arm, two arena rollovers, 1,228,800 current and
1,228,800 displayed pixels each, and all eight zero failure
words with exact receipt and normal QMP exit. The native
fixture used the original 40-byte packed layout. Combined
32-byte compact layout and offset coverage remains a
separate qualification; no game speed claim.

### R125 compact-only actual title observation

The compact-only Fest title passed all 300 mode-0 frames and
memory queries with normal QMP exit at 13.02 FPS and 13.33
MiB minimum sampled free. Nine complete mode-0 windows contain
1,101,919 output triangles (3,305,757 native emitted vertices),
114,117 packets and 8,683 ms submit time. On that actual workload
the 32-byte layout has exactly 105,784,224 authored vertex
payload bytes instead of 132,230,280 at the 40-byte layout,
26,446,056 fewer bytes across 270 flips. This is an exact
layout/vertex-count calculation, not a measured memory bus
transfer count. At the unchanged 16,380-slot capacity the
persistent vertex arena request is 131,040 bytes smaller
(655,200 to 524,160). No triangles or draw distance reduced.

The observed title rate is below the prior seven-default
Fest range. The scene and VM timings vary; the storage and
payload reductions are real, but performance improvement
is not established. Keep compact UV off by default pending
further grouped/physical regression evidence.

### R125 combined compact layout and offset qualification

The separate actual native test with 32-byte layout, attr9
size two and the offset-span option enabled together also
returned the exact indexed 24-word receipt, including the
same 104 physical offset observations, 16 formats, six
accepted fast cases, 12 fallback lookups per arm, two actual
arena rollovers, and 1,228,800 current and selected pixels per
view. All eight failure words were zero with normal QMP
exit. The original 40-byte fixture remains available.
This extends the native correctness evidence to the combined
layout and offset flags; their game timing is still separate
and both remain optional.

### R125 dual-clock fixed-key matched-work diagnostic

The revised donor-free image measures both real QPC and interrupt
timestamps around every arm; it does not convert between clocks
or assume they advance identically. The actual native protocol
passed with one common indirect sweep over 1,048,576 comparisons
per measured arm, 37,748,736 timed comparisons across balanced
and forced mismatch controls. Every checksum and guard matched.
The primary synthetic balanced mix has 914 equal keys out of
1,024, a rounded approximation of the observed terrain extension
share, not a replay of the game's exact mismatch-byte distribution.

Median old/new elapsed ratios (greater than 1 favors the new
implementation) for the balanced mix were 0.6461 on QPC and
0.5602 on the independent interrupt clock, with both AB and BA
order-stratum medians below 1. The forced first-block controls
were 0.5909 and 0.6405, and final-word controls 0.5624 and
0.6231, respectively. All six paired observations for each
domain and control showed a slower candidate. The same idle
calibration interval measured nominally 83.09 and 81.00 ms
in the two domains; no conversion or floor subtraction was
used. Thus the fixed-88 SIMD candidate is consistently slower
on this isolated software-emulated workload despite fewer
static instructions. Do not enable it by default or include
it in the next combined optimization trial. This does not
measure physical console cycles or establish a title FPS.

### R126 combined compact layout, offset span and scissor reuse

With the seven established defaults unchanged, a fresh stock
64 MiB title run enabled only the three additional qualified
options together (compact native UV, vertex offset span and
raster scissor reuse). The original Fest route reached frame
300 and the strict memory verifier and QMP quit passed. The
frame 1–300 guest-tick rate was 14.264 FPS (20,962 ms), with
nine complete 30-flip windows accounting for 3,276,375 native
output vertices and 7,823 ms of submission over 19,135 ms.
The peak sampled flight usage was 50.527 MiB, with at least
13.473 MiB free. This lies within the prior reference range;
no repeatable whole-title speed advantage is proven. Leave all
three options off by default. The slower fixed-88 candidate and
deferred presentation were excluded. Next isolate submission
costs rather than removing any geometry or draw distance.

### R126 terrain triangle specialization qualification

The default-off `RS3D_NV2A_TERRAIN_TRI_SPECIALIZE` option
specializes the existing native triangle builder at the single
sorted terrain callsite with its already-known three corners,
Gouraud mode and non-null prebuilt key. The generic body stays
unchanged; textured state and all original culling, allocation,
clip and floating-point operations remain dynamic. Ordinary
host differentials matched all 10,944 direct cases (including
612 real unmasked FP traps). The real terrain-producer fixture
matched 18,634,244 raw bytes across 364 cases, 57,780 sorted
nodes and 191,616 emitted vertices including allocation faults.
The disabled native code was identical; the optional clone is
421 static instructions versus 523 in the generic builder.

The stock 64 MiB native DLOP test then passed its actual guest
12-word receipt: 72 specialized calls, three base-key builds,
six draw records and all 307,200 compared pixels matching,
with zero errors and a normal QMP quit. This establishes
native fixture correctness, not a title performance gain.
The option stays off pending an ordinary title measurement.

### R127 passive submission phase observer (480p baseline)

The optional `RS3D_NV2A_SUBMIT_PHASES=1` observer selects one
rotating complete native submission out of 32; it does not
replace any raster, clipping, allocator or synchronization path.
The disabled four native runtime objects stayed byte identical
except for COFF timestamps. Host tests validate the seven-way
raw clock identity, nested/failure refusals and ordered output.

An actual stock-64 MiB Fest route reached frame 300 and quit
normally. The independent observer verifier reconciled eight
selected submissions from 270 eligible submits across nine
complete windows, with 31,475 input triangles, 32,805 output
triangles, 3,561 actual packets, 98,415 output vertices and
21,398 QPC stamps. Exact raw sampled QPC shares:

| Phase | Share |
|---|---:|
| Preflight | 0.17% |
| State / resolver | 9.26% |
| Clip / stage | 47.00% |
| Checks / reserve | 1.75% |
| Explicit arena drain | 0.00% |
| Pack / SFENCE | 5.59% |
| Driver / FIFO | 36.23% |

The sample contains no explicit arena drains. Clip/stage includes
clipping, vertex staging and bookkeeping; driver/FIFO includes
state programming, method submission and possible backpressure.
It does not isolate GPU execution or imply all wait costs vanish.
Raw QPC and independent kernel intervals disagree in magnitude
(nominal 555.7 ms vs 291 ms summed samples), so use shares within
the same QPC clock only, not timing extrapolations. The overall
instrumented frame 1–300 guest rate was 12.77 FPS; it is neither
a comparable optimization result nor a physical Xbox estimate.
This motivates reducing repeated canonical clip/stage and FIFO
work. All observer code remains default off. Native 720p will
need independent measurements.

### R128 terrain specialization ordinary-title comparison

The actual 480p stock-64 MiB Fest frame 1–300 rate with
only the optional terrain triangle specialization added was
13.37 FPS (22,359 guest ms). It passed strict frame/RAM and
normal QMP quit, with sampled minimum 13.262 MiB free. The
nine complete windows had 1,048,446 source triangles and
1,093,425 emitted triangles, 113,439 packets and 8,051 ms
of gross submission. This is within or below prior variation;
no sustained gain is established. The option stays off.

### R129 shared projection opportunity observer

A separate default-off sampled observer tests exact emitted
projection reuse opportunities without substituting any vertex,
changing primitive order or weakening validation. Two bounded
diagnostic tables total 32 KiB. They separately check complete
source rows/projected TL and geometry-only inputs/results, so a
UV/material seam does not masquerade as full output reuse.
Only actual clipping return paths, current draw/flush generation
and validated FP state qualify.

The host meter and real ordered submission differential passed
54 accepted and seven dropped calls, 843 unchanged packets,
206,475 bit-exact TL vertices and ten parser controls; all three
unobserved native COFF objects matched byte-for-byte. A dedicated
donor-free stock-64 MiB native fixture returned its exact
24-word result and positive PASS, followed by normal QMP quit.
This qualifies the observer on known test geometry only. There
is no actual title demand result or production reuse yet.

### R131 native 720p physical-surface qualification

The isolated donor-free test first correctly refused an encoder
with 720p disabled. After enabling only that setting on an
independent emulator test profile and cold booting the same
fixture, the real guest selected native 1280×720×32 at 60 Hz,
5120-byte color and Z pitch, on stock 16,384 physical pages.
There are precisely three scanout-capable color slots, shared
Z24S8 and separate debug surface, five 3,686,400-byte surfaces
with no extras. Actual free pages were 16,206 before mode and
11,413 after graphics initialization in the fixture (not a
loaded game or a mission peak).

All eight distinct positively retired CRT generations matched
7,372,800 actual current pixels, 7,372,800 actual selected
pixels and 6,451,200 preserved prior pixels. The original
GPU draw path issued 51 rectangles / 102 triangles, including
native coordinates beyond 640×480 and overlapping depth.
The raw actual selected CRT image was captured while frozen
and independently matched all 921,600 native pixel words,
then resumed to verified debug handoff, shutdown and normal
QMP quit. This is actual native 720p output and physical
ownership qualification on synthetic geometry, not a booted
720p game, stock mission memory guarantee or FPS result.
The original title path is being integrated separately.

### R132 integrated opt-in native HD route

`RS3D_NV2A_NATIVE_HD720=1` selects the true 720p renderer.
It remains opt-in while full mission tests are pending; it
requires the actual encoder mode and refuses unavailable 720p
instead of rendering a lower-resolution game image. The original
N64 frontend and CPU lock ABI remain logical 640×480. The
world projection uses the unchanged recovered perspective
function with 16:9 horizontal/vertical aspect, authored vertical
lens/near/far, and corresponding native physical clip/scissor.
The original stock maximum view distance is retained. The 3D
geometry itself rasterizes at 1280×720, with center-safe frontend
and HUD layout. The physical renderer preserves two logical
pictures on three scanout slots, positively retiring ownership
before any reuse and bypassing the final fullscreen copy in the
ordinary direct-present path.

Native production-device tests passed both original 16/32-bit
logical lock modes, sparse overlay conversion, untouched native
pixels, no-op repaint, both side pillars and exact domain reset.
The stock 64 MiB fixture recorded ten issued and ten positively
retired CRT images, maximum one pending, six native preservation
copies and one whole remap, zero errors and clean shutdown/quit.
A separate physical-size clip/state fixture passed all 778
cases, 182,784 exact projected bytes, and twelve scissor cases;
flag-off native clip/state objects are byte identical. The real
unchanged camera matrix body matched 2,100 nonhorizontal
coefficients and 1,540 projected test points for 140 pairs of
lenses, including wider visible sides. The integrated private
owner title linked natively. These are isolated correctness
checks; whole-title 720p flight, mission peak RAM and hardware
performance remain to be verified. No game image or media is
included in this source commit.
