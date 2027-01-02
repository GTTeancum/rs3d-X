# Native Xbox hardware measurement

The opt-in instrumentation is intended to establish a physical-console baseline
before changing the scheduling, texture ownership or vertex transformation path.
It is not an optimization. It does not assert that Xemu frame rates predict the
original Xbox, or that native 720p already meets the 30 FPS acceptance target.

## Build and collect

Use the ordinary native build procedure with `RS3D_NV2A_NATIVE_HD720=1` and
`RS3D_XBOX_HW_PROFILE=1`. The latter is off by default and requires native HD.
The measurement window defaults to 900 completed frame rows; the optional
`RS3D_XBOX_HW_PROFILE_FRAMES` accepts 60 through 1800. Keep original game data
local, enable 720p on the actual console and use an otherwise identical build
and mission route for comparisons. For the first baseline, use stock assets and
record the audio setting, console RAM size and enabled optimization flags.
Do not compare an audio-disabled build to an audio-enabled one as a speed test.

Play until the window fills, or leave the mission normally to flush a shorter
session. Collect the new `E:\rs3d-hw-NNN.csv` file. No per-frame file log writes
are performed by the profiler; the recording consumes reported RAM for the
frame and texture detail buffers. An incomplete or crash-interrupted file is
not a valid timing receipt.

```sh
python3 tools/xbox/report-hw-profile.py rs3d-hw-000.csv \
  --require-stock64 --require-native720 \
  --require-positive-retirement --require-no-drops
```

A separate origin attestation is required: the parser cannot tell a physical
Xbox from Xemu. Its timing and RAM results refer only to the captured workload.
GPU wait, vblank wait and arena wait are CPU-side intervals nested in other
phases, not independent times that can be added to the frame budget; these
are not full GPU-utilization measurements. The HAL presents the previous image
before drawing the current list. Count distinct positively retired CRT
generations, not just submissions, and compare frame-time tails as well as
average rates. Texture events use numeric resolver/size metadata, not original
asset names. The bounded detail list can overflow while aggregate counters
continue to be recorded.

## Capacity guard

The native build checks the existing 3,000-slot per-object polygon sort scratch
before mutation and reports refused queue reservations, vertices and triangles.
The separate existing 4,096-vertex load bound is unchanged. This does not
increase either ceiling and does not certify every legacy object/scene limit.
Do not accept timing from a workload that silently loses geometry.

## Next steps

1. Collect console baseline(s) with a reproducible mission/craft and measured
   memory headroom, including the high-density cases.
2. Implement explicit ownership/fences for vertex arenas, render targets and
   texture use/frees together. Wait only at reuse boundaries; preserve the
   genuine scanout-retirement contract. Do not use push-buffer CALL/RETURN.
3. Move suitable object/clip-space projection and clipping to the vertex
   program, retaining an explicit CPU fallback for incompatible cases.
   Compare projected scenes and clipping visually; allow documented precision
   differences rather than demanding bit-identical GPU arithmetic.
4. Measure after each change, then reduce redundant native state/texture
   writes and address ordering-safe opaque draw grouping. Preserve transparency
   and original draw distance.
5. Attribute any anomalous blended polygon to the actual primitive and state
   before changing rendering semantics.

No original game data, hardware captures or XBE are included in this source
checkpoint.
