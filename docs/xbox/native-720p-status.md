# Native 720p status and renderer handoff

## Verified stock-memory configuration

On a stock 64 MiB Xbox model in Xemu 0.8.141, the following opt-in combination reached the original N64 frontend, created and saved a fresh pilot, selected Fest through the original bridge and hangar, and completed 300 original early-flight gameplay frames at native 1280×720 (32-bit scanout, 5120-byte pitch).

```sh
export RS3D_N64_FRONTEND=1
export RS3D_STOCK_MAX_DRAW_DISTANCE=1
export RS3D_NV2A_NATIVE_HD720=1
export RS3D_NV2A_SHARED_SHELL_SCRATCH=1
export RS3D_NV2A_QUEUE_SEED=16384
export RS3D_NV2A_NATIVE_INDEX8=1
# Optional diagnostic counters, not a production requirement:
export RS3D_NV2A_QUEUE_DEMAND=1
```

The render options remain independently opt-in. Use the existing NXDK build workflow with the owner's verified game executable and assets. A private instrumented silent test used these render options; the title's ordinary asset files were not modified. This is not a recommendation to disable audio in a release.

| Measured actual guest result | Value |
|---|---:|
| Original gameplay frames | 300 |
| Measured intervals / positively observed distinct CRT retirements | 299 / 299 |
| Guest clock interval | 19,846 ms |
| Simulation and distinct displayed updates | 15.066/s in this Xemu run |
| Lowest available physical memory | 1,419 of 16,384 pages (5.543 MiB) |
| Memory sample failures | 0 of 300 |
| Largest observed gathered list | 19,143 vertices / 656 draw keys |
| Final queue capacity | 32,768 vertices / 1,024 draw keys |
| Queue growths / allocation refusals | 1 per arena / 0 |
| Live indexed texture handles at final frozen census | 50 |
| Native indexed vs counterfactual RGBA page equivalents at census | 98 vs 196 |

No measured physical Xbox FPS or full-mission/audio-enabled acceptance yet. Maximum stock PC draw-distance targets (16 near, 24 far) were verified in the guest. Do not confuse exposed native update/retirement rates with emulator host FPS or hardware measurements.

## Recovered failure points

Prior native 720p configurations hit actual kernel physical-memory exhaustion in the original title frontend: a 64×64 texture requested 16 KiB when zero physical pages were free; enabling exact shared CPU shell scratch got past that, but the Fest hangar later tried a padded 128×64 texture (32 KiB) with only three physical pages left. Both triggered an ordered display-list submission failure and a title relaunch. The combined configuration above cleared both stops.

The smaller *initial* CPU arena allocation is growable; it is not a geometry cap. The exact indexed path preserves opaque authored CI4/CI8 indices and palette behavior, with a fallback to the ordinary RGBA representation for ineligible materials. The indexed fixture's actual contiguous allocation reduction for its two test materials was 24,576→12,288 bytes; the growable queue fixture and indexed fixture passed independently. Neither proves an individual in-game speedup.

## Outstanding issues / pointers

- A large translucent blue, piecewise straight-edged polygon is visible across sky and terrain in the Fest frame captured from the actual CRT after the frame-300 marker. Its source has not been established. Compare an identical original pose and selected physical generation across the RGBA-only and indexed paths, and across the common optical field of the 480p and 720p paths. In `src/hal/hal_link.c`, the original flip precedes the next render, so a frozen CPU queue alone does not identify the displayed primitive. Avoid suppressing any draw merely because it is visibly large.
- CPU queue demand: `src/bgfx_glue/modern_exec.c` (`Reserve`, `GpuPolyWithBase`, `GpuPoly`) and `src/xbox/modern_submit.c`; `src/xbox/modern_clip.c` implements the native clipping boundary. The present optional first-allocation seed and demand counters are correctness-tested, not a final memory-limit fix for upgraded models. The original per-object sort scratch in `src/hal/hal_frame.c` and the transformed-vertex bank deserve explicit bounds/error handling.
- Backface rejection before queueing needs parity with the actual GPU winding and with clipped, near-plane-crossing, two-sided, degenerate and mirrored cases. Do not treat a polygon's positive or negative determinant as sufficient without validating cull conventions and the authored fans. The longer-term static model geometry path must preserve per-node transforms, material and per-corner attributes, clipping, LODs, depth and blending.
- Texture storage/fence pressure: `src/bgfx_glue/modern_tex.c`, `src/xbox/bgfx_texture.c`, `src/xbox/nv2a_draw.c`. In nine complete ordinary 30-frame 720p gameplay profiling windows, 270 successful indexed updates were initial allocations, not palette rewrites. A safe first-fill optimization must prove unreferenced owner/backing identity and preserve all fences on exposed, updated, reused and failed handles. The nominal QPC fence/copy terms overlap other timings and are not a physical-FPS prediction.
- Rendering performance: `src/xbox/modern_submit.c`, the optional shared-projection source and the GPU packet/fence paths. Actual 720p input load averaged about 4,581 triangles and 499 draw keys per 30-frame-window update across the observed Fest sample. A low-confidence model is not hardware acceptance. Target remains sustained 30+ FPS at native 720p on physical stock Xbox, with headroom for dense scenes.

## Source checkpoints

- [Native 720p integration](native-720p-integration.md)
- [Shared projection fidelity](shared-projection-reuse.md): optional, separately tested, not enabled for the above game run.
- [Growable queue proof](../../tests/xbox/growable-queue/README.md)
- [Native indexed texture fidelity](native-indexed-textures.md)
- Generic source-only checkpoints: `f7ca60e`, `35dc570`, `94e3833`. No original game media, converted model archives, borrowed firmware, generated game binaries, full game captures, or private logs are included in this handoff.

