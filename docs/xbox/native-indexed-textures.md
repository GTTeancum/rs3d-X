# Exact indexed texture storage on the original Xbox

`RS3D_NV2A_NATIVE_INDEX8=1` opts into a smaller native representation for qualifying materials. It is **off by default**. This changes GPU storage, not game assets, material definitions, render resolution, draw distance, sampling mode or geometry.

## Eligible textures

Only an original opaque CI4 or CI8 material with a single base level, its complete 16- or 256-entry RGB palette, and one converted index byte per texel may qualify. The native padded width and height must be powers of two from 16 through 1024. The indexed allocation must take fewer 4 KiB pages than the ordinary RGBA allocation. Clamp and single-level flags are allowed; keyed, alpha, alpha-plane, unsupported-flag, non-beneficial and mip cases keep the original path and its refusal rules. Failure to allocate the smaller format still tries the existing RGBA path.

One contiguous native allocation owns both the original indices in rectangular Morton order and an aligned 256-entry ARGB palette. CI4 indices outside the authored table resolve to entry zero, not modulo 16. The original CPU material data remains live for sampling, locks, converted frames and palette rotation. Updating an indexed native texture observes the ordinary engine-completion fences before modifying it; it does not omit a fence for a first fill. Freeing the handle does not leave a palette allocation behind.

## What was actually verified

A donor-free 64 MiB Xemu guest used 1280×720 native presentation and drove the ordinary material converter alongside the indexed path. Across four phases per arm, **3,686,400 current pixels and 3,686,400 positively selected scanout pixels per arm** matched, with eight issued and eight retired presentations. The test covered two qualifying textures and five deliberately ineligible cases, six palette rotations, four original frame conversions/unlocks, invalid CI4 indices, and an old-palette draw followed by a palette change and another draw without an intervening frame boundary. The fixture shut down normally with all ten failure fields zero.

For its two qualifying textures together (64×64 CI4 and 64×32 CI8), the guest kernel reported **24,576 bytes** of actual contiguous allocation on the ordinary path and **12,288 bytes** on the indexed path. The three-page difference applies to these two tested allocations. Live and peak page equivalents in the generic optional counter are representation accounting, **not measured system-wide free RAM**. This does not establish ordinary-game memory headroom, FPS or physical-console compatibility.

The host tests check exact indices and palette words, guarded source/destination page boundaries, both CPU descriptor layouts, failed allocation followed by RGBA fallback, both allocation attempts failing followed by retry, and a rejected upload that must not clear the dirty bit. See [the standalone fixture](../../tests/xbox/native-index8/README.md) for reproduction.
