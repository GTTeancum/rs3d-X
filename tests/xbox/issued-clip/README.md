# Private clip-to-NV2A packet qualification

`RS3D_NV2A_CERTIFIED_CLIP_BATCH=1` is optional, off by default. It requires
the fast bit classifiers and normal x86 SSE scalar compiler configuration.
There is no public "trusted vertex" switch: `xbox_NvDrawTL` always performs
the full ordered checks on callers' arrays. The private entry takes only
state and texture and consumes the submitter's committed vertex count once.
No resolver/callback runs between arming the receipt and consuming it. The original HAL holds its render semaphore across flip and render; both production callsites are profiling alternatives of the same native submission.

For screen triangles the successful clipper validates finite XYZ/W/UV before
copying the TL record. Every world path, including six-plane fallback/fan
triangulation, emits only after validating the projected XYZ and bounding
the finite result. The same proof holds for a packet containing both forms.
Do not infer the type of the whole packet from the current draw: an overflow
can flush after clipping a triangle and before committing it. UV is checked
again at the native boundary: finite inputs can become nonfinite in an edge
interpolation. Positive reciprocal W is also not implied by projection on
all FP modes. For ordinary positive normal W and +0 or positive normal depth
at most 1, integer tests preserve the old results without adding FP flags.
Any atypical W/depth instead runs the full old validator from the beginning;
no published pointer, concurrent writer or mutable draw descriptor is trusted.

All pointer/count/state/scissor/texture/buffer checks, data sent to the GPU,
FIFO order, cache visibility, draw-distance and gameplay remain unaffected.
The GPU never owns the CPU staging array. A separate encoder that did not
obtain its data from this exact serialized clipper must keep the public API.

- `check.sh host NEW_OUT` checks complete ordered TL bytes and packet state,
  resolver/draw failures, a real mixed screen/world callback boundary,
  receipt reuse/refusal and per-mode floating-point status from independent
  compiled implementations. `check.sh xbox NEW_OUT` builds the same synthetic
  test as `issued-clip-order.iso`; it does not launch or accept a test.
- `build-raster.sh NEW_OUT` builds `issued-clip-raster.iso` with both real
  production submit paths and the real NV2A receiver. It compares every
  current and just-submitted pixel for seven synthetic scenarios and checks
  original rejection for invalid raw X, real post-interpolation invalid UV,
  invalid resolver-modified input, duplicate and unarmed private submissions.
  The numerical/ordered receipt is not a replacement for the pixel test.
- Use `xbox_issued_ordered[16]`, `xbox_issued_numeric[12]`, and for the second
  image `xbox_issued_raster[16]` with `xbox_issued_failure[8]`. Receipts must
  terminate with PASS and zero failure; a mounted or running image proves
  nothing. No benchmark claim follows from synthetic correctness.
