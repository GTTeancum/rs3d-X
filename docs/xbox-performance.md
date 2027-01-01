# Original Xbox renderer performance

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
