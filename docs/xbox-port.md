# Original Xbox port: development checkpoint

This fork targets the original 64 MiB Xbox with NXDK, not a Windows emulator
or a later Xbox. Keep the upstream standalone decompilation as the gameplay
implementation. Implement only the platform services and display/input
interfaces needed on the target.

## Release acceptance target (2027-01-01)

Native **1280×720 progressive** output on a stock 64 MiB original Xbox,
with a sustained 30+ FPS floor in heavy gameplay and an engineering
headroom target of 40+ FPS. The original N64-style frontend and maximum
stock PC draw distance remain mandatory. Preserve original gameplay and
authored assets; do not achieve the target by reducing draw distance or
upscaling a lower-resolution gameplay framebuffer.

The currently verified 640×480 native route is the development baseline,
not the release target. Xemu is useful for correctness and controlled
relative profiling; its measured FPS alone is not a reliable projection
of physical console throughput. Actual hardware verification remains
required for the performance floor. Native 720p feasibility, memory
ownership, aspect and scene coverage must be established before claiming
release readiness.

## Current title checkpoint

- **Frontend:** the original N64-style console frontend is the default.
  Native Xemu cold boots reach its title, pilot selection/letter wheel,
  level selection, original briefing and hangar, chapter and mission intro.
  Its passcode wheel also accepts the original PC level-unlock code.
- **Persistence:** a real pilot was committed to the native Xbox data
  partition; an independent cold launch loaded it through the original
  three-slot console interface.
- **Flight:** an uninterrupted stock-64 MiB Xemu run completed the original
  opening and reached live Mos Eisley; over 1,440 mission frames and
  successful yaw/pitch steering in both directions were observed. The actual
  pause/Continue menu freezes and resumes the original player simulation.
  Separate original menu/bridge paths entered live Barkhesh (level 1)
  and Kessel (level 8).
  Frame captures are the actual 640x480 Xbox guest framebuffer, not
  host previews.
- **Rendering:** native NV2A screen-space depth, fog, blend, texture and
  clipping fixtures pass. The former terrain/ship cut-through was corrected
  on actual guest flight. Dense-scene performance is still a priority.
- **Input:** real neutral emulated USB receipts pass the bounded freshness
  test; scripted input drives actual original game control. A physical
  controller test remains outstanding.
- **Audio:** the native silent PCM buffer/timer lifecycle passes in Xemu.
  The actual game's sound initialization and playback are not yet verified.
- **Distribution:** source only; users supply the exact original game
  executable and assets. No release-ready XBE or disc is claimed.

The sections below preserve the sequence of development checks. Earlier
statements that a boundary is still unverified describe that milestone;
the newest verified result and remaining work are summarized above.

## Initial reproducible platform checkpoint

- NXDK revision `112f0f4a52076a6db1f8f67c6ca7b118cc9341e9`, including its
  pinned submodules; LLVM/LLD 20.1.8. The SDK hello sample builds a native XBE
  and XISO. This is a toolchain check, not a game build.
- The GOG 1.2 donor executable is documented by upstream in
  [versions.md](versions.md). The donor remains outside this checkout.
- The NXDK/Clang i386 COFF path now emits the address aliases used by the
  standalone source. The synthetic check below validates them with all four
  calling conventions and cross-object linkage at -O0 and -O2.
- Three existing source translation units (math, camera utilities, HAL view)
  compiled as COFF-i386 objects after the alias change, with 63 address
  aliases in total. No gameplay result or native title link is claimed.
- NXDK's native critical section is 28 bytes, not the original 24-byte
  inline GSYS lock. The memory manager keeps its exact 0x34-byte state and
  uses a separate native lock. The four standalone file, resource, thread
  and input lock variables similarly own native locks while keeping their
  original-image annotations. The bounded GlobalAlloc adapter supplies
  stable, aligned blocks, zero initialization and real allocation failure.
- Memory, file, resource and input translation units compile for i386 COFF
  (64 existing address aliases, standalone compile checks without SDL3). Generic allocation tests pass 5,120 cases.
  The donor-free upstream image-layout audit passes with 3,021 data, 1,045
  function and 119 library pointers. This is not a native game link.
- Native thread cancellation uses a real stop request, semaphore wake and
  join, not a fabricated Win32 TerminateThread. The resource worker remains
  cdecl at its original address and has a native stdcall entry wrapper. On
  shutdown the worker is joined before its resources are released.
- Native HAL timer hooks use a real 10 ms Xbox worker, kernel semaphore and
  events instead of a desktop WinMM DLL. The actual HAL diagnostic started
  and joined two workers in stock-64 MiB Xemu, recording 19 callbacks in
  each 200 ms collection interval and no callbacks after either join.
- A separate native GSYS thread/memory diagnostic in the same emulator
  verified deletion of a suspended record without entering its procedure,
  actual running worker entry and semaphore wake, successful join, and
  exact recovery of the 64 KiB synthetic allocation budget.
- Native fullscreen application lifetime now owns a real Xbox display and
  quit event; the original startup consumes the actual XBE path and actual
  kernel/system information. NXDK CRT main calls the standalone WinMain
  rather than manually entering a later game function. The desktop GDI
  debug window is excluded only on Xbox (no image-layout pointer references);
  native logging uses the debug channel and writable E: log.
- The native application diagnostic confirmed real XBE path, 730 MHz
  rounded from twenty clock samples, 640×480×32-bit guest video, two display
  ownership/quit/release cycles, and 32 ms elapsed via the original
  stdcall timeGetTime import after a 30 ms wait. No desktop DLL or fabricated
  HWND is needed for this native lifecycle.
- The CRT source now compiles using the pinned allocator's actual usable-size
  API and a native x87 assembly binding preserving ST(0) and the control word.
  A separate native Xemu fixture passed 903 math comparisons, special cases
  and a byte-exact ten-byte extended-register return. Other original CRT
  imports are still unresolved at full title link.
- Current standalone compile inventory: all 28 non-log-window GSYS/HAL units
  compile, and the optional desktop GDI log window is deliberately excluded
  on Xbox. A wider donor-free compile of 210 selected non-audio C units
  accepted 202, with eight failures (including one include-path mismatch
  for the already native-linked clock adapter). This is compile coverage,
  not a title link, renderer or gameplay result. The no-original image
  relocation assembly also builds as i386 COFF.

With the verified NXDK and LLVM command-line tools on PATH:

```sh
bash tests/xbox/check-aliases.sh
bash tests/xbox/check-global-memory.sh
bash tests/xbox/build-hal-timer-fixture.sh /path/to/new-timer-output
bash tests/xbox/build-gsys-thread-fixture.sh /path/to/new-thread-output
bash tests/xbox/build-app-platform-fixture.sh /path/to/new-app-output
bash tests/xbox/build-x87-fixture.sh /path/to/new-x87-output
```

The fixture builders only produce private diagnostics. They do not
run Xemu or include original EXE data. In a normal fresh Xemu launch, the
diagnostic receipt symbols in their linker maps record the worker results
from the guest itself. These are component results, not game boot evidence.

## Integration order

1. Finish the native build configuration and standalone address binding.
2. Bind the original startup sequence to native file, memory, clock and
   controller services. Unsupported service calls must fail explicitly.
3. Use a native NV2A/pbkit rendering backend at the existing HAL boundary.
   Keep the original logic and render state; do not require desktop bgfx.
4. Verify a normal launch into the original menu and then into a mission
   inside stock-memory Xemu. A linked executable or an isolated test is not
   proof of a playable port.

Do not commit an installer, game data, extracted media, donor executable,
private firmware, generated donor data, or an XBE/ISO containing game data.
Owners must supply their own game files.

## Native GPU checkpoint

The independent NV2A/pbkit backend in `src/xbox/nv2a_draw.c` uses real
contiguous GPU buffers, native shaders, depth, scissor, culling, channel
write masks, alpha test/blend, swizzled textures, and explicit presentation.
It accepts the existing transformed/lit D3D vertex ABI. Texture upload
and update convert RGBA8 to the Xbox's native memory format.

The donor-free diagnostic passed a normal stock-64-MiB Xemu boot with
two real presentations and a clean shutdown. Its guest readback verified
triangle/background pixels, depth rejection, alpha and additive blending,
scissor, winding culling, individual channel masks, alpha rejection,
swizzled repeat sampling, modulation, independent RGB/alpha selection,
texture update and destruction. The receipt ends in `0x50415353` (PASS).
This is a component fixture, not evidence of a title frame or menu.

To build the private fixture, install the pinned NXDK toolchain (including
its Cg assemblers) and host bison, flex and m4, then run:

```sh
bash tests/xbox/build-nv2a-draw-fixture.sh /path/to/new-gpu-output
```

The narrow Xbox bgfx texture bridge and the existing modern texture,
blit and executor source units compile as native Xbox i386 objects.
The title's texture conversion, render-state adapter, fog, clipping and
full submission route remain to be integrated and verified. A full
title link, normal launch and mission are not yet established.

The Xbox draw-key decoder uses the existing executor's exact BGFX state
fields, with explicit refusal of unsupported sampler, depth, blend or
enhanced-rendering states. The revised stock-memory Xemu fixture passed
864 combinations of depth, blend, cull, color mask and depth write, plus
texture-key and refusal checks, followed by the same native pixel receipt.
Fog and clip-space conversion are not yet integrated.

The Xbox pre-transform adapter now maps the existing ModernDraw clip-space
contract (the original shader's pixel and depth equations) to native TL
triangles, clips against all six homogeneous planes, and preserves the
already-projected ABI. Unsupported enhanced lighting is refused. The
native fog stage implements the original selected RGB interpolation
without changing alpha; the vertex's original specular-alpha factor
travels as secondary RGB, with the NV2A specular output explicitly enabled.
The latest stock-memory Xemu fixture passed original projection/clip/refusal
checks, all prior state and GPU readbacks, and fog endpoint/midpoint
(blue, red, 0x80007f) and mixed RGB/texture-alpha (0x8000407f) samples.
Two native presentations and shutdown again passed. Full title submission,
texture conversion integration and the normal title boot are still open.

The native draw-list submission bridge accepts existing ordered ModernDraw
runs, prechecks contiguous bounds and supported states, converts each
triangle using the original clip-space/TL path, resolves native textures,
and submits whole triangles in bounded 4095-vertex batches. A stock-memory
Xemu fixture passed real clip-space yellow and RGBA8 texture green/alpha
pixel samples through this bridge (two submissions, one fully clipped
triangle, one native texture binding), plus non-contiguous-run refusal.
The full original texture converter and title frame lifecycle remain open.

The original texture conversion pipeline now has a separate stock-memory
Xemu component fixture. The existing D3D converter and modern texture
implementation produced RGBA32, animated RGBA32 updates and indexed
palette rotation; the native bridge uploaded each result and the ordered
draw-list bridge rendered it to the guest framebuffer. Eight actual
readback samples matched the original colors and alpha, both textures
were released through the real deferred-destruction path, and presentation
and shutdown passed (receipt 0x52535458 ... 0x50415353).
The fixture uses synthetic pixels only, not title assets. Run
`bash tests/xbox/build-modern-texture-fixture.sh /path/to/output`.
Normal title mode and frame-lifecycle integration remain open.

The native frame backend can reserve a separate GPU render target for the
pending game picture. A real Xemu fixture verified that an independent
shell presentation left that picture intact, then copied the pending
surface through native GPU texturing into the rotating display buffers.
Nine exact red, green and blue readbacks confirmed the ownership and
presentation sequence; invalid target transitions were refused and
shutdown succeeded (receipt 0x52534652 ... 0x50415353).
Run `bash tests/xbox/build-nv2a-frame-fixture.sh /path/to/output`.
This is the frame-ownership primitive, not the title HAL integration.

The native Modern HAL device now owns the original two-picture swap
contract and shared depth. Its stock-memory Xemu fixture passed real
mode enumeration, a 640×480 physical mode with 16-bit logical locks,
a shell upload that preserved the pending game picture, alternating
game pictures, a 32-bit logical mode change, gamma ramp invocation
and clean shutdown. The original heightmap scratch allocator and
texture implementation are linked; the executor allocation/reset boundary
is a separately identified fixture seam. Actual guest samples include
RGB565 red/green and xRGB32 0x123456, with the corresponding matching
NV2A presented colors (receipt 0x52534456 ... 0x50415353).
Run `bash tests/xbox/build-modern-device-fixture.sh /path/to/output`.
Full original display-list executor integration and title startup still
need verification.

The original display-list executor now links with the native HAL device,
original light/heightmap/math implementations, texture converter and
native x87 adapter. A stock-memory boot ran genuine DLOP_CLEAR commands
through the executor, ordered run submission and NV2A; the same red,
green, blue and 0x123456 framebuffer values survived the real shell/game
swap and logical 16/32-bit mode transitions. The synthetic fixture counted
three render starts and finishes; unneeded world queries trap. This is an
actual original-executor component test (receipt 0x5253444c ...
0x50415353), not a game boot or mission. Run
`bash tests/xbox/build-modern-dl-fixture.sh /path/to/output`.

The original standalone registry adapter now also builds for NXDK. It
mounts only the existing writable E: data partition when necessary
(no formatting or replacement of a mounted volume), stores settings
on E: rather than the read-only game disc, and uses a real same-volume
kernel replace for its INI. A stock-memory Xemu fixture actually wrote,
read and replaced a synthetic settings file, checked case-insensitive
queries, short-buffer refusal, DWORD and string encoding and removal.
The two persisted values and cleanup passed (receipt 0x52535247 ...
0x50415353). Cold persistence across a separate emulator launch was not
tested; the real written bytes were independently read inside the guest.
Run `bash tests/xbox/build-registry-fixture.sh /path/to/output`.

Native system-service bindings now return actual kernel memory statistics,
mounted-volume types and volume information rather than a fabricated PC
configuration. Stock Xemu verified 64 MiB physical memory, real D: optical
and E: fixed drive classification, a successful optical filesystem query,
the original standalone English date/time format, DOS file time encoding
and basic US key translation (receipt 0x52535359 ... 0x50415353).
The existing GOG data search checks the real D:\DATA\BUNDLE.000 path on
Xbox and the CD verification branch remains unchanged when enabled.
The GSYS device enumerator now selects the native renderer exclusively.
Six formerly blocked original source units compile with the native
service declarations; additionally all 55 selected game object, level,
AI, effects and shell-video source units compile as native i386 COFF.
These are compilation and isolated guest results, not actual title
launch evidence. Run
`bash tests/xbox/build-system-services-fixture.sh /path/to/output`.

The native XID backend now supplies the existing GSYS joystick ABI from
actual completed USB transfers. It accepts standard Duke/Controller S
20-byte reports only, gates by device identity and completion, rejects
short or stale reports, maps the existing pad defaults and preserves
original PC input ranges, D-pad angles and button numbering. The
donor-free decoder verified synthetic directions/buttons and malformed
reports. A separate real Xemu USB controller S attached to the internal
hub was enumerated by the guest as vendor/product 045e:0289, type/subtype
01:02, input/output report lengths 20/6; 99 of 100 polling iterations
received a validated neutral report. No-controller guest polling also
passed without false input (receipt 0x5253494e ... 0x50415353).
The actual original GSYS input, buffer registration, poll and force
feedback bookkeeping link passed another Xemu run with 100 valid
controller polls, absent mouse/keyboard remaining invalid, original
GUID formatting and clean shutdown (receipt 0x52534749 ... 0x50415353).
These are emulated USB reports; physical stick motion and rumble are
not yet verified. Run the corresponding
`tests/xbox/build-xid-input-fixture.sh` and
`tests/xbox/build-gsys-input-fixture.sh` scripts.

## Full native link and first uninterrupted title startup

The new `tools/xbox/build-native.sh` builds the existing complete standalone
source and its pinned upstream zlib/JPEG dependencies, native GPU shaders,
NXDK platform bridges and SDL2 PCM adapter. It produces a native XBE only
from the exact supported owner GOG EXE; `none` builds a donor-free link audit
that must not be launched. The script does not package game data. Supply the
original owner's game files separately, never commit the generated data or
disc. Use a clean recursive checkout of this fork's dependencies, the
pinned NXDK/LLVM toolchain, the NXDK shader tools, and Python 3 with
`pefile` available (the native build runs the existing upstream
`tools/make_image.py`). Keep any derived build output outside the Git
checkout. A dedicated NXDK checkout should use
`tools/xbox/prepare-nxdk-audio.sh` before the audio build; it only bounds
the pinned SDL2 worker's shutdown wait, and does not pretend the device
consumed buffers. The generic silent PCM fixture now completes its native lifetime: real
callback cursor 4,096 bytes, 18 periodic timer callbacks, stable timer
after cancel, Stop, buffer Release, device Release, and final PASS.
The samples in this fixture were silence; it does not establish title
audio playback or sound parity. Actual title audio remains unverified; continued game regressions
use the original SoundCard=FALSE option. No protected soundtrack is
extracted, reconstructed or played.

The complete donor-free native link resolved all symbols. The first
owner-derived native XBE then linked successfully and was normally launched
on stock 64 MiB Xemu with sound explicitly disabled through the original
SoundCard=FALSE setting for this private test. The genuine guest log
confirmed the original WinMain, actual native input device enumeration,
GSYS memory/thread/filesystem/resource managers, native NV2A HAL, game
application thread, module subscription and ApplicationRun through
InitFettDefaults. The next unresolved boundary is the Fett frontend
initialization; no main menu or mission is claimed. The private diagnostic
reads the real guest log ring, not a host-side simulation.

Build in a fresh output directory with the pinned SDK, LLVM and populated
upstream submodules:
```sh
bash tools/xbox/build-native.sh /path/to/owner/ROGUE-SQUADRON.EXE /path/to/new-output
```
Use `none` in place of the owner EXE for a link-only diagnostic. A separate
`RS3D_BOOT_SILENT=1` private test configuration uses the original title's
sound-disabled setting and preserves the real exit/assertion log. It is
not a production launch mode.

### Frontend startup and native thread stack

The next uninterrupted owner boot created and saved the actual high-score
file on the writable Xbox data volume. The English GOG edition may omit
the optional language table; initialize its empty-table fields on that
failure path so the original inline default strings remain valid.

Native logs confirmed that the four original embedded GUI font pages
decode and enumerate their authored glyphs (256, 256, 256 and 127).
The initial 8 KiB GSYS worker stack was insufficient: the original
Win32 CreateThread argument is an initial commit size, while the
supported PE reserves 1 MiB and the NXDK implementation passes the
requested size directly to the fixed Xbox kernel stack. In particular
the first Win_Update call uses a 10,000-byte automatic rectangle array.
The native adapter now preserves the original 1 MiB reserve while
retaining the original requested size in the GSYS record.

A fresh stock-memory owner XBE launch with this change completed the
previously failing menu-bar construction and the entire original Fett
initialization, including startup script and authored font resources.
It entered the original game state loop. It later stopped on a native
assertion; this is not yet a verified title menu or mission. The private
boot remains sound-disabled, and game resources are not included here.

### Original opening sequence on stock Xemu

A real guest stack trace of the following stop identified the pinned
NXDK PDCLib's unimplemented `lrintf` (the implementation asserts
unconditionally). The renderer invokes it for vertex color conversion.
The Xbox renderer now uses native i386 `FISTP` leaf routines for
`lrintf` and `lrint`, honoring the current x87 rounding mode and
returning the Win32 signed 32-bit long without changing the game-side
render path. The x87 fixture has explicit independent expected results
for all four rounding modes and range cases.

With this change, an ordinary owner XBE boot continued into the
original game state loop and the original title/opening sequence. Two
genuine 640x480 guest framebuffer captures from the same cold boot
showed the authored title logo and the opening 3D flight scene.
They came from the actual native presented buffer, and were not
manually entered test routines. Later polling found the original
frontend title resource load and active Fett_Begin; an interactive
menu, controller-driven flight and sustained performance are not yet
verified. Sound remains disabled through the title's original config.

### Actual frontend / player roster reached

The first title-view load originally returned with zero objects because
the pinned NXDK PDCLib `%s` scanner treats leading whitespace as a
matching failure. The authentic owner title view has an indented class
line, and the guest successfully read its header and object count before
the class conversion returned zero. The native build now compiles a
narrow, public-domain SDK scanner source-copy correction into the title.
It leaves the user's SDK checkout unchanged, restores standard leading
whitespace and suppressed assignment behavior, and does not rewrite
the authored view. The independent scanf fixture covers those exact
conversion contracts and existing integer/character conversions.

The ordinary native owner XBE now successfully loaded all three title
view objects, followed the original scripts into the 122-object
`rogueLogin_P.slb` player roster, and produced the authentic player
roster with rendered buttons and text in the stock 640x480 guest.
No manual entry or host rendering was used. The guest remained in the
normal application loop. Controller-driven profile creation, menu
navigation and a playable mission remain unverified.

The front-buffer lock implementation also now mirrors upstream
`modern_dev.c`: the software front mirror remains authoritative across
shell locks/uploads and is refreshed only after a GPU flip; back locks
still read the real back picture. The expanded device fixture checks
mirror ownership and refresh across a flip.

### Console frontend (Xbox default)

The owner selected the N64 frontend. The existing upstream N64 recovery
already contains the original 3D title models, Start/Options menu, three
save cards, letter-wheel name entry, hangar and mission select. Xbox
now enables those existing frontend branches by default with
`RS3D_N64_FRONTEND=1`. It does not enable unrelated N64 gameplay tuning.
Set `RS3D_N64_FRONTEND=0` at native build time for the older PC shell
development path. The N64-only controller-diagram labels are still
unrecovered upstream; see [the source comparison](n64.md).

An ordinary, sound-disabled owner disc cold boot in stock Xemu (64 MiB)
followed the original opening sequence and rendered the actual
640x480 console Start/Options screen. The guest remained running and
returned a genuine presented-buffer capture. No internal jump or test
input was used for that cold boot.

The prior PC shell input regression established a genuine menu
transition to Rogues Gallery after the existing joystick code consumed
a left-stick-right and accept sequence. This was a private
synthetic XID-decoder input replay, **not a physical controller test**.
The optional `RS3D_TEST_PAD_REPLAY=1` build mode requires
`RS3D_BOOT_SILENT=1`, a valid attached neutral controller, and a
private script. It never overrides non-neutral hardware input. It is
excluded from ordinary builds and does not change the original
menu state. The console-title observation extension is for regression
testing the original menu transitions only.

Xbox console frontend save persistence uses a separate versioned,
checksummed file on E: containing the game's original 0x414-byte
settings/slot/high-score block. The standard PC roster is not used
for the console's three slots. Writes use a same-volume atomic replace;
invalid existing saves disable writes rather than silently replacing
data. The private silent build uses a separate test filename.
The independent save-format fixture passed three-slot round-trip,
all 1,060 single-byte corruptions, and malformed bounds. This change
compiles and links in the native build; full in-game new-pilot,
save/reload and mission entry are being tested in Xemu.

The follow-up Xemu regression entered Start with a synthetic A report,
reached the original Select Game cards, selected the empty first card,
entered three letters using the original letter wheel, accepted the
original confirmation, and entered the real 3D Select Level screen
for Ambush at Mos Eisley. Actual 640x480 guest frames confirmed all
three screens. The path used the original state transitions and
normal native input decoder, not manually-entered functions.
The console save initialization was moved to the actual
`InitFettDefaults` service-start path: `PC_StartShell` enters the
game loop and therefore does not return to its caller at startup.
The next regression exercises the original briefing and hangar
states and an isolated persistent Xbox test disk to establish a
save reload. No active mission or physical controller interaction
is claimed yet.

### First uninterrupted original mission in Xemu

A fresh stock-memory Xbox guest run (R17) used only the original
console state machines and private synthetic input through the
production XID decoder, starting from the actual cold boot. It
committed pilot AAA to the first console save slot on an isolated
persistent FATX data disk, advanced through the briefing bridge and
X-wing hangar, completed the authored chapter crawl and mission intro,
and entered Ambush at Mos Eisley with the original HUD, terrain,
other craft and camera. Six distinct actual guest framebuffer
snapshots during the live mission confirmed continued scene updates;
the emulator was then shut down via QMP. These are actual 640x480
guest frames, not host previews. The initial mission flow is proven,
but physical controls, speed, visual parity (including ship/terrain
occlusion), sound, and completion of a mission remain unverified.

The two native Xbox bridge/hangar instruction lines now identify Y
(description) and B (cancel) in the existing five languages, following
the original menu's C-right / cancel mapping. A subsequent private
flight-input diagnostic observes original active player state and
records the actual game loop's frame number, input, orientation and
position; it does not alter the game's simulation. The pending
flight and save-reload tests are separate from the completed R17
cold-to-mission evidence.

A second independent cold launch (R18) on the same isolated writable
test disk verified the native save reload: the guest logged
`Xbox console save: loaded`, displayed the actual AAA pilot card and,
on its normal accept path, went from the select-card state directly
to level selection without re-entering the name. A synthetic Y report
produced original menu edge 0x1; the original Mos Eisley description
appeared on the actual guest framebuffer, with the corrected English
Y/B prompt below it. This is a real persisted save/reload and decoded
menu-input check, not an injected profile or a physical pad test.
The ordinary (non-replay) native silent build also linked; its map
contains no replay entry point.

### Raster depth correction and bounded upload arena

The intermittent craft/terrain occlusion seen in the first mission
led to a native depth-only clear regression: the old renderer kept
a nearer red triangle after an explicit far Z write, in both serial
and arena modes. Changing near/far culling alone did not change that
failure. The precise cause is the pinned pbkit target setup enabling
W-based depth (CONTROL0 bit 16), even though the port submits already
projected screen-space Z plus homogeneous W for texture interpolation.
The [Xemu v0.8.141 pixel shader implementation](https://github.com/xemu-project/xemu/blob/v0.8.141/hw/xbox/nv2a/pgraph/glsl/psh.c#L1044-L1093)
independently distinguishes those two depth paths.

After selecting screen Z depth on each native target while retaining
texture perspective and stencil writes, **both** serial and bounded
arena Xemu fixtures passed the varying-W overlap, actual far
depth-only clear, close-depth comparisons and perspective-correct
texture tests. Each also preserved five 4,095-vertex uploads across
an arena wrap (mask 31). The four-slice arena avoids a full GPU idle
wait per draw; it reuses storage only after real FIFO/raster completion
and can fall back to the original allocation on a fragmented stock
console. The measured synthetic five-upload interval was 55 guest ms
on the serial variant and 24 guest ms on the arena variant, with the
same sampled pixels. This is a bounded guest fixture, not a
measured mission FPS improvement. Use `RS3D_NV2A_SERIAL=1` for
serial comparison builds. The full mission visual/flight retest is
next.

The preceding original mission regression rendered over 360
actual frames and admitted a synthetic negative stick report at the
normal player loop; a positive pulse was missed when the slow guest
crossed the requested timing window between polls. A later diagnostic
will anchor each pulse to its first actually delivered sample and log
exact IEEE-754 pose words instead of the pinned console formatter's
unsupported floating-point conversions.

The native wholly-inside triangle path now avoids six redundant
polygon-copy passes while still applying exactly the same projection,
color and fog conversion. Every partial or invalid case uses the
unchanged clip loop. A separate reference build on the actual Xbox
guest compared 50,000 deterministic scenarios, including 427 refused,
1,999 clipped-away, 31,352 one-triangle and 16,222 multi-triangle
outputs. All results, counts and complete sentinel-initialized output
buffers matched byte-for-byte. The guest fixture timing was 2,014 ms
(reference) versus 1,923 ms (fast path); it is not a game FPS result.
The combined depth/arena/clip title and corrected mission-input
diagnostic are linked and being retested through the normal saved
pilot and mission path.

The combined regression (R32) cold-started the saved pilot, completed
the original chapter crawl and intro and entered active player flight.
The first anchored raw XID stick pulse reached the original simulation
as +641 over 21 delivered samples, changing heading from -36.00 to
-95.49 degrees. The opposite pulse was -641 over 24 delivered samples,
changing heading back to -28.92 degrees. Released-stick frames through frame 510 then
retained that heading while position and camera continued updating.
More than 1,050 live mission frames were logged without a trap.
An actual 640x480 guest framebuffer shows the complete X-wing without
the earlier terrain/sky cut-through. This verifies both steering
directions through the original player path and the depth correction
in the actual title, **not** physical-controller input, combat, mission
completion, sound, full visual parity or target-hardware frame rate.
The Xemu guest clock between frames 120 and 510 advanced 37.321 seconds
(approximately 10.45 loop frames/guest second); performance remains
an active optimization target rather than a release-ready claim.


### Fresh native controller report after a slow frame

The emulated Controller S was independently tested with eight real
350 ms frame gaps, beyond the existing 250 ms receipt lease. The
baseline correctly refused all eight immediate reads, but the actual
pending USB completions arrived in 2 guest ms each. The corrected
native read permits at most eight 1 ms waits for a genuine completed
packet from the same device generation, with no stale bytes or
synthetic fallback. The corresponding guest fixture accepted all eight
on the first call (longest call 4 guest ms, aggregate 25 ms); every
receipt was neutral, and shutdown still refused reads.
Build the fixture with `RS3D_XID_NO_WAIT=1` for the original immediate
read baseline. The next full title build will exercise this correction
alongside the original input and flight control.

### Faster original-input regression and profiling

The optional private replay now observes the opening cutscene, chapter
scroller and mission intro and uses the existing original A-button
skip controls. It never sets a mission, skips an initializer, or
changes a frontend state directly. R39 cold boot reached the same
active Mos Eisley mission through the same saved N64 pilot, bridge,
hangar, scroller and intro states; first player frame was at guest
tick 82,899, versus 172,277 for the uninterrupted R32 run. The
full cinematics remain part of the uninterrupted baseline.

Native display profiling records only real work: every thirty flips,
the number of submits, ordered draw runs, native packets, input/output
triangles and clipped-away triangles, plus target-begin, submission,
completion and flip guest-clock intervals. It is not a replacement
renderer or a measurement of frame rate on physical Xbox hardware.

### Target-scoped native GPU state reuse

Repeated draw runs no longer resend identical shader, raster and vertex
format state within one target lifetime. Every target reset/clear
invalidates the cache; actual texture binding and vertex slice offsets
are still issued per draw. The depth/arena and full native draw-state
Xemu fixtures passed with the cache enabled, including blend, fog,
scissor, color masks, texture update and lifetime checks.

The original title's matched static Select Game view gives a
repeatable comparison with identical work: every 30-flip sample had
6,450 ordered runs/packets, 13,860 input/output triangles and zero
rejected triangles. Five baseline samples had median submission 295 ms
and total window 1,327 ms; six cached samples had median submission
187.5 ms and total window 1,091.5 ms (about 36% lower submission time
and 18% shorter full window). These are Xemu guest-clock measurements,
not physical Xbox FPS. R40 also reached the original mission with
both steering directions and the complete rendered craft and terrain.
The ordinary native build now enables this validated cache; set
`RS3D_NV2A_STATE_CACHE=0` for a reference build.

The optional `RS3D_NV2A_PACKET_BATCH=1` groups adjacent native push
commits without changing the GPU method sequence: the four vertex
attribute bindings remain ordered and each draw retains its original
triangle begin/end boundaries. The largest grouped commit is 102
DWORDs, within the pinned pbkit's 128-DWORD limit. Both the native
depth/arena and broad draw-state fixtures pass the identical pixel
receipts with state cache and packet batching enabled. A combined
title regression is pending, so this remains an explicit opt-in.

The wholly-inside clip path also preserves the exact original packed
RGBA instead of quantizing integer channel values again; already
quantized fog is not rounded twice. The unchanged full six-plane
reference from the prior source and the candidate agreed on all
50,000 native i386 scenarios (427 refusals, 1,999 clipped-away,
31,352 one-triangle and 16,222 multi-triangle results), including the
complete sentinel-initialized buffers and arbitrary alpha bytes.
Guest fixture timing was 1,825 ms (reference) versus 1,760 ms
(candidate). This is exact component parity, not a measured game
frame-rate increase.

### Reproducible private owner-data build

A fresh R43 build compiled 333 standalone C source units and its pinned
dependency objects from scratch, linked the owner-derived XBE and
verified the ordinary entry point with no replay symbol or replay
script. The actual Xemu framebuffer reached the N64-style START /
OPTIONS menu with the original opening intact. This private regression
uses the original SoundCard=FALSE option; title sound remains unverified.

For the tested GOG 1.2 installation, use a dedicated NXDK checkout,
LLVM 20.1.8, Python 3 with `pefile`, and the recursive source
dependencies. The optional private silent build and owner-data staging
can then be reproduced without extracting or downloading media:

```sh
RS3D_BOOT_SILENT=1 bash tools/xbox/build-native.sh \
    /path/to/your/Rogue-Squadron.EXE /path/to/new-private-build
bash tools/xbox/stage-owner-disc.sh \
    /path/to/new-private-build/bin/default.xbe /path/to/your/installed-game \
    /path/to/new-private-disc
```

The stage script checks the eight required opaque GOG files and their
sizes, refuses an existing output directory, compares all staged files
byte-for-byte and creates a private XISO with the pinned extract-xiso.
The verified stage contained the same nine files and 69,031,223 bytes
as the previously tested R43 disc (including the private XBE).
Missing-file and existing-output refusal tests also passed. The XISO
is for the owner only; never add it or any original game data to Git.

The optional `RS3D_FAST_FINITE=1` uses the IEEE-754 binary32 exponent
instead of calling the pinned x87 PDCLib classifier for each geometry
validation. The actual i386 guest compared 1,004,096 bit patterns
against the existing library, including both signs, every exponent,
zero, subnormal, infinities and NaNs: every classification matched.
The extended clip parity fixture also matched all 50,000 cases against
the earlier full six-plane source (2,390 refusals, 1,920 clipped-away,
30,090 single-triangle and 15,600 multi-triangle outputs), including
NaN/Inf, subnormal, signed-zero and finite extreme inputs. The full
native NV2A draw-state fixture passed with state caching, packet
batching and the classifier enabled. A direct original-title flight comparison is running;
the classifier remains opt-in until the combined title result.

### Combined original-flight regression

R45 cold-started the original saved N64 pilot and mission with the
validated state cache, grouped packets, byte-color clip path, finite
classifier and fresh USB receipt handling enabled. The actual original
player accepted both horizontal pulses (+/-641, 24/27 delivered
samples) and both vertical pulses (+/-641, 15 samples each).
The first pitch pulse changed pitch from approximately -47.5 to
-17.7 degrees; the opposite changed it back to -49.6 degrees.
An actual Start report entered original loop mode 5 and the authored
pause menu. Position, heading and camera remained unchanged across
subsequent paused frames. Original Continue selection is a separate
pending regression; Start alone did not resume.

The dense early-flight 30-flip sample in R45 submitted 81,466 input
triangles and 15,948 GPU packets over 4,633 guest ms, of which 3,139
were submission. The prior baseline's similar sample submitted
84,753 triangles and 17,000 packets over 6,367 ms, including 4,800
submission ms. These are similar, not identical, dynamic flight
workloads; the exact matched menu comparison above is the stricter
performance control. Both grouped packets and the finite classifier
are now enabled in the ordinary build, with
`RS3D_NV2A_PACKET_BATCH=0` and `RS3D_FAST_FINITE=0` reference switches.

### Original console passcode wheel with the PC code table

The retained eight-character console wheel in the matched PC executable
has a zero-padded backing string, while its original PC passcode
checker hashes ten dash-filled characters. The N64-style Xbox frontend
therefore pads only the two missing bytes before calling the original
PC checker. No new codes, N64 ROM data or progression rules are added.

R50 used the actual cold-booted title, selected OPTIONS and PASSCODES
using normal decoded directional/button input, rotated the real
original wheel and accepted each stationary letter of WIMPAMI using A.
The original ENTER CODE action returned success (1) and set original
progress bit 0, the PC level-selection unlock. The guest then exited
via QMP. This is an actual menu-input and original checksum-table
result, not a substituted profile, direct level selection or N64
passcode-table emulation. The private regression observes the real
wheel and typed length; it does not write either.

R51 verified the actual original Continue row: Start entered mode 5,
the captured player position and camera were unchanged between paused
frames 30 and 60, and A selected Continue. The original loop then
returned to mode 0; a subsequent horizontal +499 input was processed
for seven samples, changing heading and advancing position again.
The guest quit through the monitor after this receipt. This is the
normal pause/continue transition and actual simulation resumption,
not a manually set loop mode.

### Compact native vertex color and fog attributes

The opt-in `RS3D_NV2A_PACKED_VERTEX=1` retains the original packed
ARGB and the replicated fog byte in the upload slice instead of four
CPU-normalized floats for each attribute. The NV2A normalized UB_D3D
format supplies the same RGBA shader inputs; the pinned
[Xemu OpenGL vertex adapter](https://github.com/xemu-project/xemu/blob/v0.8.141/hw/xbox/nv2a/pgraph/gl/vertex.c#L105-L115)
and [Vulkan adapter](https://github.com/xemu-project/xemu/blob/v0.8.141/hw/xbox/nv2a/pgraph/vk/vertex.c#L162-L171)
both independently describe that normalized BGRA path. Position and
texture coordinates retain their original floating-point format.

The upload stride is 40 rather than 64 bytes (37.5% less vertex
storage, with the same 16,380-vertex arena capacity). The actual
stock-memory depth/arena and broad native GPU fixtures passed the
same color, alpha, mask, depth, texture and fog pixel receipts with
the compact format. The original-title comparison is still underway;
the packed format remains opt-in until that result.

R54's actual title also reached the original N64 pilot, bridge, hangar
and live mission with the compact attributes. Start froze the player and
camera, A on Continue resumed the original simulation; a +499 steering
input was then accepted for ten samples before the monitor quit.
The complete rendered craft, terrain and HUD were observed in the actual
guest framebuffer. The compact format is now enabled by default for its
verified 393,120-byte arena storage saving and equivalent native pixels.
The timed dynamic scene work varies; no uniform packed-format FPS
improvement is claimed. Use `RS3D_NV2A_PACKED_VERTEX=0` to compare the
previous float-attribute format.

### Second original mission from the console frontend

R59 used the actual original passcode wheel and PC checker to enable
the sixteen original mission choices, returned to the N64 title,
loaded the persisted pilot, and selected the next mission through
the real bridge input. The original unlock mask was 0x0000ffff and
the highlighted level changed from 0 to 1. The original briefing,
hangar and full mission introduction then entered live Barkhesh
(level 1) with an active player and advancing flight/camera positions
through frame 30. The actual guest framebuffer shows the distinct
terrain, sky and X-wing; the emulator quit through the monitor.
This is original title selection and live second-mission execution,
not a manually injected level or a claim that the mission was won.

R58 then rebuilt the entire current default configuration in a fresh
directory, using the source-only build and owner-disc staging scripts.
Its link map contained no replay entry point, and the private ordinary
silent disc reached the original N64-style START/OPTIONS menu in Xemu.
The framebuffer was read directly from the real contiguous Xbox guest
memory (the validated pbkit display pointer and 2,560-byte pitch),
rather than a simulated or host-rendered screenshot. QMP stopped the
emulator normally after the capture.

### Bounded coordinate clamp and byte quantization

The optional `RS3D_FAST_CLAMP=1` preserves the pinned PDCLib's
coordinate clamp (after the existing finite admission) and positive
byte quantization without repeatedly calling `fminf`, `fmaxf` and
`floorf`. It explicitly preserves positive zero on either zero sign,
the original NaN/Inf clamp behavior, and forces the same binary32
rounding of the addition before the nonnegative integer conversion.

A native i386 fixture checked all four x87 rounding modes, 417,408
quantization results and 1,247,241 finite clamp results against the
actual pinned library: every result matched exactly. The extended
50,000-case original six-plane reference also agreed byte-for-byte
with the candidate, including input refusals, exceptional values and
untouched output sentinels. The guest synthetic clip fixture measured
1,843 ms (reference) versus 793 ms (candidate, about 57% lower interval).
The original-title regression was subsequently completed (R65, below),
and the exact-parity path is enabled by default. The component interval
is not a measured game FPS increase.

R62 independently repeated the original passcode and saved-pilot
route on a disposable test disk. Eight ordinary right-direction
bridge inputs produced all eight observed highlights from level 1
through level 8, without changing memory or forcing selection.
The original briefing, hangar and intro then reached the active
Kessel train mission (level index 8). Its player and camera
advanced through real frame 30 and the actual guest framebuffer
showed the distinct orange sky and terrain. The guest was shut down
normally through QMP. Three distinct original missions now have
verified live player entry; completing a full mission and the
remaining level set are separate goals.


R65 exercised the fast clamp on the ordinary cold N64 route to Mos
Eisley: the original briefing and hangar, both directions on each
flight axis, original Pause, Continue, and further steering after
resume. The actual stock-64 MiB Xbox guest reported mission frame 342
with the original camera and player advancing. The exact selected-pilot
menu workload remained 6,450 draw packets and 13,860 triangles across
30 flips, without clipping. A nearby dense flight window processed
80,392 input triangles and 16,313 packets in 3,015 guest ms, submission
1,728 ms; earlier R45 dense windows had similar but not identical
workloads. These are emulator timings, not a controlled hardware FPS
benchmark. The final offscreen framebuffer read stalled in QMP, so
R65 supplies an actual game-state log but no new image or clean-exit
receipt. The exact binary32 fixture and successful original-title
flight control/pause/resume justify enabling the fast clamp default;
it can still be disabled with RS3D_FAST_CLAMP=0.


R66 verified the original mission lifecycle in one uninterrupted native
Xemu guest on a disposable snapshot of the persisted pilot. Twenty-five
ordinary controller replay events entered Mos Eisley and confirmed the
original Abort Level default No returned to the same pause-menu row.
Selecting Yes then produced the original result 0/LOOP_EXIT, deducted
one life (3 to 2), presented the original tally mode 2, and advanced
through its actual wait phases 1 and 3 to phase 5. The original frontend
returned to the bridge with the same pilot and Continue state. It then
relaunched through the original briefing/hangar, the unskipped chapter
crawl and mission intro, and live frame 30. Finally the original Abort
Game confirmation produced result 6, retained two lives, cleared
Continue, and returned to the real N64 title. The run exited normally
through QMP. The read-only chronological verifier
`tests/xbox/verify-mission-lifecycle.py` independently checks the full
sequence; `tests/xbox/mission-lifecycle.pad` is the actual synthetic
controller replay. Neither test changes game state directly. This is
not a completed objective, earned medal or unlocked-level claim.

The independent generic PCM ring pattern fixture (R64) observed a real
4,096-byte native SDL callback with exact matching rolling checksum,
but did not reach the 12,000-byte two-wrap requirement over the
bounded interval. It failed honestly at stage 8 and quit normally.
The title remains silent; investigate native continuous-buffer
completion separately without exercising title music.

R67 independently ran the opt-in direct-to-batch staging variant in
the native Xbox guest using synthetic geometry. Both original and
candidate executed the actual clipping, state and submission code.
The ordered trace matched all 59 cases, 844 packets, 206,349 complete
32-byte TL vertices, 576 resolver calls, six matching rejection cases
and the 4,095-vertex maximum packet. Copies into staging dropped from
6,673,728 bytes across 69,369 calls to 7,968 bytes across 81 calls;
these are instrumented fixture counters, not measured gameplay FPS.
The exact guest receipt passed and QMP quit normally. The candidate
was initially default-off (RS3D_SUBMIT_DIRECT_STAGE=1) until the
whole-title flight regression documented below.

R68 qualified the optional native vertex arena DMA window against
the actual Xbox kernel physical-address service. It passed 28
synthetic layouts, 1,146,600 exact address comparisons, 3,655 injected
page/end faults, 3,751 total refusals, and 163,800 authentic kernel
lookup comparisons over four retained allocations. The qualification
used 524 real kernel probes. An unqualified or foreign address still
uses the unchanged kernel lookup. R68b independently ran the actual
packed/grouped NV2A rendering fixture: all expected sampled depth,
scissor, texture, alpha, blend and fog pixel values agreed and the
guest PASS/normal QMP exit were observed. This scope does not cover
unrelated DMA addresses or prove a live-title speedup. The option
was initially default-off (RS3D_NV2A_ARENA_DMA=1).

R72 and R72b independently ran the compact and full original
display-list producer through the genuine native graphics pipeline.
Both returned identical 16-word guest receipts including all original
texture lock, draw, and pixel assertions, and quit normally. The
independent host comparison used 4,096 synthetic frames and exact
canonical TL/row/key/clip bytes: 140,217 queued vertices, 19,215 keys,
46,739 triangles and 14,219 matching rejections. Native-only queue
stride falls from 76 to 36 bytes: initial 65,536-vertex allocation
from 4,980,736 to 2,359,296 bytes. The removed fields are PC-only
shader inputs, not original transforms or lighting admission.
RS3D_NV2A_COMPACT_QUEUE=1 was initially default-off pending actual
whole-title performance/regression evidence.

R74 ran the real native texture lifecycle fixture with optional
Morton upload cursor and actual guest samples, all passed and
QMP quit normally. The independent dual update host oracle covered
2,479 calls (1,994 accepted, 485 refused), 7,665,619 written synthetic
texels and 304,574,188 destination/guard bytes, including linear and
unqualified-swizzle fallback and in-place alias cases. Exact output,
write order and retirement fence counts matched. The option replaces
repeated bit-by-bit Morton address construction inside actual dirty
power-of-two texture uploads, not texture ownership or lifetime.
RS3D_NV2A_MORTON_UPLOAD=1 was initially default-off pending the matched
whole-title run; dirty-upload frequency was not yet measured.

R69/R70 compared the N64 Elite Rogues gallery's actual sole Back row
using the same six-event controller route on disposable disk snapshots.
The prior console reconstruction treated row zero as the PC erase
row and opened screen 10 (erase confirmation); the test never chose
anything on that screen. The corrected N64 handler checks the real
row's action/target, rather than its position, so the same ordinary
input returned to Options (screen 2) without changing the scoreboard.
Both guest runs exited normally via QMP. This also covers the gallery
used after the original game-over route. The PC-shell branch is
unchanged. The six-event reproduction is `tests/xbox/gallery-back.pad`.

R77 tested the combined Xbox console save publication using the real
native FATX mount, staging-file replace, writer and decoder on an
exclusively created disposable directory in a snapshot. It performed
76 completed writes, 133 exact complete-block readbacks (138,852
bytes), 19 demonstrations of the prior split scoreboard/pilot state,
19 old and 19 new coherent blocks, and 38 actual staging-open
refusals due to a directory on the temporary filename. All three
synthetic pilot slots and all three earned-grade values were covered.
The fixture removed only its own directory and quit normally.
No real pilot save, real mission award or power-loss test was involved.

The N64 port stores scores and pilots in one container, unlike
the original PC paths. The original Tally medal comparison and rank
calculation now stage the scoreboard until the existing final
Save_StoreCurrent publishes both as one commit; the public normal
HighScores_Insert still immediately publishes its original result.
This Xbox-console-only storage boundary is deliberately not a change
to the original mission, rank or medal rules. The original live
mission-win/tally/persistence sequence remains to be checked.

R75/R76 located the continuous PCM limitation without title media:
the real analogue CIV reached the last queued buffer and its PICB
reached zero by 100 ms; digital CIV/PICB never changed through ten
guest seconds. The actual IRQ trace saw two real analogue IOC events,
two queued descriptors, zero DPCs, and no digital completion.
This is consistent with the tested Xemu 0.8.141 AC97 implementation,
whose S/PDIF voice is not advanced by the analogue output callback.
The stock pinned SDK's two-output waiter waits for both, so only
one (or zero) real application callbacks appeared in the earlier
generic pattern trials.

R79 ran an explicit analogue-only native diagnostic using the
same synthetic, non-musical 6,000-byte ring. It accepted three actual
callbacks (12,288 bytes, more than two complete wraps), real cursor
288, exact rolling/expected checksum 0xdf6a5aad, and passed Stop,
Release and device shutdown, then quit normally. It did not pretend
that a digital descriptor completed. This test-only option can be
reproduced using RS3D_XEMU_ANALOG_PCM=1 with
`tests/xbox/build-pcm-pattern-fixture.sh`; the source generator
checks the exact pinned MIT HAL hash, preserves notices and writes
an isolated copy. It does not change normal title builds or claim
physical-hardware S/PDIF/audio parity. Title-media playback has not
been exercised.

### Whole-title paired native rendering regression

The baseline and A+B+C+D builds used the same owner EXE, data, stock
64 MiB Xemu configuration, saved-pilot snapshot, original N64 frontend,
and 15-event controller replay, both with coarse detail profiling.
Both launched through the original menu, briefing, hangar and intro to
Mos Eisley; horizontal and vertical inputs were observed, real original
Pause and Continue were exercised, and further steering took place after
resume. Both QMP quits were normal. The combined flight also went through
the original mode-1 respawn before pause/resume; input timing and flight
positions were not identical, so these are not identical game-physics
trajectories or a controlled combat FPS comparison.

The exact static selected-pilot menu workload repeated 6,450 ordered
packets and 13,860 input/output triangles, 30 submissions/30 flips
with no rejected triangles. Across five baseline and six combined
windows, the median complete guest interval was 1,475 → 1,087 ms
(26.3% lower), submission 196 → 133 ms (32.1% lower), and the
original display-list gather 195 → 81.5 ms (58.2% lower).
The maximum CPU producer queue allocation fell from 4,980,736 to
2,359,296 bytes (2.5 MiB saved at this actual stock-64 MiB run);
the peak live GPU texture bytes remained 3,917,824 for both.
The actual rendered dense flight workloads were not identical; example
baseline 75,536 input triangles/15,473 packets in 2,833 ms vs
combined 73,048/13,512 in 2,889 ms. No controlled dense-flight gain
or physical-hardware FPS is claimed. Individual exact component
fixtures plus the combined original-title regression and direct queue
memory reduction support the default native optimization stack.
Every optimization can be independently disabled with its flag = 0.

`RS3D_NV2A_DETAIL_PROFILE=1` is an optional diagnostic (off by
default) that adds coarse display-list gather/pre-submit, queue, dirty
texture upload, GPU-retirement, and residency fields to the existing
30-flip profile. It measures real completed work, not every individual
triangle or an assumed world-culling interval. Because the boundary
flip presents the previous buffer, compare equivalent workload counts
and window ordering rather than associating a tick with a screenshot.

R80 entered Barkhesh using only the original title, actual passcode
wheel and accepted code, real level selection, briefing/hangar and
intro. The read-only mission and convoy observers saw five original
transport actors and three supporting actors spawn. All eight
naturally held at their original path event 1 waiting for flag 7,
then resumed on ordinary neutral player input by frame 480. There
was no forced flag, actor spawn or game result. The five transport
destroy events were observed at frames 1169, 1191, 1470, 2437 and
2566; their actual actor flags raised original counter 13 from 0
to 5. The original non-demo mission predicate emitted LOST/event 4
at frame 2567 and result 2, loop 6, flags 0x40, before the clean
QMP exit. The objective verifier accepted 16 real samples and the
original loss condition; the success verifier correctly refused.
This is a genuine neutral-flight gameplay failure, not a blocked
emulator, a mission win, a medal or a pilot save award. The next
ordinary controller run will follow the original visible objective
direction rather than replacing either gameplay or scoring.

The sparse read-only observers are gated by RS3D_TEST_PROGRESS=1
and require silent N64 mode; they preserve normal source behavior.
The actual controller route and independent original objective,
tally, disk and cold-reload verification tools are in
`tests/xbox/escort`, `tests/xbox/objective-samples` and
`tests/xbox/progress`. A disposable disk snapshot does not establish
a separate cold pilot reload.

R81 independently passed the optional shell scratch reuse native
device fixture, including actual lock/flip/texture/depth pixel
assertions and two reuse checks. The matched host ownership/pixel
oracle exercised 96 backend lock/flip/mode cycles, 147,456,000
exact pixel checks per arm, 192 snapshots, 288 reads, 20 deliberate
allocation refusals and 96 nested refusals. The exercised CPU-buffer
peak was 4,915,200 → 4,300,800 bytes; this is the fixture, not an
estimate of total title memory. The option borrows an inactive
back mirror only inside the original dual semaphore ownership
interval, and retains the pre-fence pixel snapshot.

R82 passed the actual native original texture lifecycle fixture with
the optional variable-length CPU palette allocation and reproduced
the prior exact guest pixel receipt. The independent host comparison
covered 144 texture creates, 720 original rotation attempts, 420
dirty uploads, 198 actual boundary releases, 54 replacements and
18 allocation refusals, including ASan/UBSan and zero outstanding
owners. The original palette count controls the allocation and
every access, not a speculative borrow of mutable texels. Native
descriptor size is 32 bytes plus 0/48/768 palette bytes rather than
800 bytes fixed. These remain separate default-off options pending
a full original title regression; no title-resident allocation count
or speed benefit has yet been measured.

R83 independently passed all 4,096 real native baseline/candidate
visibility fixture cases, with exact ordered state and projected
triangle/clip output bytes, and exited normally through QMP.
The two options change neither world cell traversal nor level
visibility distances: the first stops the pure common-plane mask
intersection when it is already zero; the second skips only a
fixed-depth clipping pass absent from a conservative mask union
and ORs in every newly created cut vertex's classification.
The companion 16,000-case four-way host suite matched 6,033,044
canonical bytes and 71,166 projected vertices. Its actual plane
passes fell 43,682→19,712, edges 149,271→66,617, while all 32,522
intersections remained exactly identical. The 2,597 previously
absent bits introduced by cuts are why a static union is not used.
These are fixture work counts, not measured game performance.

R84 independently passed the actual native lean preflight variant:
61 full ordered submission cases, 852 packets, 206,475 exact
TL vertices, 581 resolver requests, late mutation refusal and
valid-scissor replacement, and normal QMP exit. Direct-to-batch
is enabled in both comparison arms. The first validation-only pass
uses the same original state decoder without materializing unused
output; the second still decodes the current live draw and
observes late mutations. The independent host state oracle covered
786,433 records, 1,572,866 preflight/resolver decisions, exact
ordinary output and sanitizers. These three options remain
separate and off by default until original-title tests, not an
assumption of fewer game triangles or an FPS improvement.

R85 was an independent genuine Barkhesh launch using a bounded
ordinary XID steering exercise from the actual submitted original
HUD compass-arc bounds only (no hidden actor positions, target
lookup, firing, or game-state writes). It stayed neutral when the
arc was absent or stale, and observed 1,329 visible/steered fields.
The actual start writer was identified: at frame 426 original
Actor_ApplyEventResult set flag 7, nested in a genuine flat zone 21
entry by a non-player body. The five transports and three supporting
actors then advanced beyond the original wait.

The steering test hit the original player-death/retry flow rather
than winning: transport counter 13 was 3, two transports still
alive, and original player death events at frames 1187, 1867 and
2248 reduced pilot lives from three to zero. The original loop
then produced result 3, flags 0x140, and real game-over tally mode 3.
The actual normal pilot write succeeded and the existing serialized
1,044-byte slot block was read back exactly: highest level, rank,
grade and medal bytes all remained zero. The guest quit normally.
This is real game-over and same-session save proof, not objective
failure threshold 5, a successful objective, an earned medal, or
separate cold persistence. The sparse tracing and HUD-only replay
are test-only, under silent progress/replay flags; ordinary source
and game controls are unchanged. A dedicated ordinary primary-fire
exercise is next, separate from any more aggressive steering.

R86 ran the combined native original display-list fixture with
all four enabled optimizations and the five additional independent
shell/palette/common-plane/fixed-depth/preflight options explicitly
enabled. Its entire native pixel/texture/state receipt matched the
previous full and compact fixtures, and QMP quit normally. A real
whole-title timing comparison with these additional options is
separate from that exact combined component proof.

R87 verified the optional alias-safe inline finite-bit classifier
on the pinned native i386 target: 135,680 classifications and
50,000 full clip vectors, including 2,390 refusals and 1,920 empty
outputs, with the exact original output digest. The synthetic
same-input component intervals were 1,685 and 885 guest ms, not a
whole-title FPS result. R88 then passed the actual native NV2A
pixel/depth/scissor/texture/blend/fog fixture with the same expected
samples and normal QMP exit. The independent host suite compared
35,655,680 exact binary32 patterns plus full clip output and
sanitizer controls. Direct COFF analysis explains the candidate:
the compiler emits actual libc calls for tiny standard bit copies;
the alias-safe builtin removes 28 of 29 such call sites in the
native clip unit and six of twelve in NV2A draw, without changing
the floating-point classification rules. The option
RS3D_NV2A_INLINE_FINITE_BITS=1 remains default-off until the
separate matched full-title trial; no physical FPS claim.

R89 independently verified actual primary-fire input and object
admission in original active Barkhesh flight from the normal cold
N64 route. One short ordinary X-pressure replay delivered three
XID polls, selected valid controller zero, original installed
primary mask 0x4 (X), and filtered original X at frames 90 and 91.
Original gameplay accepted two player shot requests, and the
actual unmodified object factory returned bound player primary
objects (frame 90 object ID 234, frame 92 object ID 72). The
unaltered original hit counter remained zero. The filtered input
was neutral at frame 93 and through frame 150; no unbound primary
objects were observed. The native guest ended normally via QMP.
The chronological verifier in `tests/xbox/escort-control-audit`
independently requires the exact pinned controller replay, original
binding, ordered shot sequence, allocated/bound objects, and final
neutral recovery. This is authentic controller-to-shot/object
admission proof; it is not evidence of a rendered laser pixel,
target acknowledgement, damage, a hit, objective win or medal.
All added witnesses are read-only, test-only, and require the
silent progress/replay build. No automated target search or firing
based on a radar blip is used.

The subsequent isolated L-only whole-title pair (same A–D defaults,
F/G/H/I disabled) both genuinely completed the original cold N64
title, Mos Eisley four-direction flight, Pause/Continue and
post-resume steering, with clean QMP quits. They each produced
five 30-flip menu windows with matching geometry (6,450 packets,
13,860 input/output triangles) and queue size/stride. The observed
submission medians were 165 → 102 ms, but full guest interval
medians were 1,268 → 1,342 ms. The independent strict analyzer
rejected these as controlled whole-title performance matches
because baseline had 305 live textures/3,698,688 bytes and the
candidate 296/3,624,960 bytes in all five static windows (no uploads
in those windows); the dense flight workloads also differed. Thus no net FPS gain is claimed from
this pair and the L option remains default-off pending stronger
matched workload evidence, despite exact native fixture parity
and successful real title control sequences.

R90 independently verified both genuine ordinary analog pressure
controls in live original Barkhesh flight. The replay applied LT119
then RT119 at separate frame gates, both below the original digital
trigger threshold, with neutral between and after. LT delivered five
XID samples, decoder +448, installed Z-axis inversion 1 and actual
original controller −448 (−0.4375). The real X-wing target and
actual speed initially fell from 2.625 to about 2.50625. RT delivered
seven samples, decoder −448 and actual original +448 (+0.4375);
the actual speed rose through 2.8125, 3.0 and about 3.0067 before
returning to 2.625. All buttons, both sticks, shots and hits stayed
zero. Actual original controller and X-wing were neutral through
frame 165 and the guest quit normally. This distinguishes delivered
analog input from actual original motion, establishes LT as brake
and RT as thrust for this unchanged pilot, and supports the next
legitimate escort controller trial. Nothing changed the original
control physics or fabricated a mission outcome.

R91 independently combined the previously proven LT brake and X
fire with ordinary compass steering in a separate original
Barkhesh mission. The test observes the submitted HUD compass arc
and counts hostile palette-C texel centers inside the original
enabled nontransparent radar fan using its native texture mapping;
it does not read enemy coordinates, a hidden target, or aim state.
Only bounded ordinary controller reports are generated. This is
not an automatic target lock or an assumed visible enemy pixel.

The actual guest reported 1,043 HUD-steered fields, 61 X-request
fields and 622 LT-request fields, 41 bound original player primary
objects, and 22 actual source-matched deceleration observations.
Two original outgoing contact probes at frame 1849 had source IDs
393 and 458, target 467; both had acknowledgement zero and
zero synchronous direct target AI health writes. The original
contact counter was 2, but no target health loss or kill is claimed.

Eight convoy actors spawned and passed their real start wait.
Three transports genuinely died and raised original counter 13
to 3; the remaining two transports were still alive when original
player deaths exhausted the three pilot lives. The read-only life
witness tied the settled deaths to original flight collision
consequences at frame 1569 (ground, HP about 14.35→0), 1746
(ground, about 16→0), and 1853 (non-ground collision kind 2,
about 130.08→0). The original game-over result 3, tally mode 3,
and actual unchanged 1,044-byte pilot disk readback were observed,
followed by normal QMP quit. No objective win, enemy damage, award
or separate cold reload is claimed. Independent verifiers keep
real control actuation, projectile allocation, contact probes,
receiver acknowledgement, direct AI health changes and life
consequences separate. The test remains observation/control only;
original game simulation, scoring and rules are unchanged.

The additional F/G/H1/H2/I whole-title pair used identical A–D
defaults with L off; both independently cold-launched the original
N64 route and completed authentic Mos Eisley flight, Pause,
Continue, and further steering, then quit normally. The real
native 30-flip clip-path diagnostic reconciled all 44 baseline
and 43 candidate windows with original submission counts.
In the strict current-workload static pilot subset (four baseline
and five combined windows) both had 13,860 screen-preprojected
triangles, 6,450 packets, 305 live textures and 3,698,688 live
GPU bytes, identical CPU queue and no texture uploads. Observed
median submit was 205→170 guest ms, complete interval
1,528.5→1,368 ms, gather 110.5→131 ms; ranges overlap and
inherited texture lifetime histories differ. The exactly matched
scroller row had 600 actual clip-space fallback triangles,
3,600 plane passes, 11,550 edges and 1,200 intersections, zero
empty; submission was 133→135 ms. Dense real flight windows
had differing geometry/resource workloads, so no controlled
flight speedup or independent contribution is claimed.
These five extra options remain off by default.

Optional RS3D_NV2A_CLIP_COUNTS=1 adds count-only completed
screen-preprojected, wholly-inside and real six-plane fallback
classes, empty result subset, and actual plane/edge/cut counts to
the existing coarse profile. For example the original baseline
flight window at tick 81,286 processed 2,340 screen, 56,058
inside and 5,667 fallback triangles, not 64,065 fallback tests.
Its 357 empty triangles are successful clipping, not unsupported
effects. It does not record coordinates or alter the renderer.

Optional RS3D_NV2A_ORIGINAL_DITHER=1 restores the original D3D6
render-mode byte dispatch: 0 disables dither, 1–3 enable it,
4–255 retain the previous state. It carries that bit in the native
cache key and emits NV097_SET_DITHER_ENABLE. R92's isolated
native donor-free fixture passed on stock-64-MiB Xemu: eight
fenced PGRAPH CONTROL_0 readbacks matched the expected bit 22
with no other bit changes; the five encoded state writes were
0,1,0,1,0. Before and after presentation, 8,192 endpoint samples,
4,096 matching paired endpoints and 128 guard samples passed.
318/2,048 aligned middle-gradient pairs differed across adjacent
strips (not a same-coordinate crossover or proof of exclusive
dither causality). This is real device-state and synthetic-pixel
evidence, not a claim of ordinary title demand or visual parity.
The option remains off by default. Reproducible fixture source:
`tests/xbox/original-dither/`.

R93 ordinary N64 frontend Corellia route passed on stock 64 MiB
Xemu, with a fresh original passcode entry, rank-0 pilot and three
normal bridge RIGHT presses. The original hangar default mask 0x10
showed snowspeeder ID 4 in slot 5; the next available displayed craft
was Y-wing ID 1 in slot 3, whose original state-3 A handler explicitly
rejected the selection. LEFT returned to slot 5, A accepted, and
real `Frontend_SelectCraft` returned the snowspeeder. The original
handler/model bound live player object 47 with secondary type 6.
A normal +LX report decoded to 499 and drove five consecutive
original Speeder_Control updates (frames 45–49, turn +0.487305),
changing actual yaw/roll; release returned turn to zero and the
ship/camera continued through frame 90. Original mission update
also revealed a goal (hidden mask 0xf→0xe, completed 0).
The terminal event and normal QMP quit passed the independent
route verifier. Secondary type configuration is not cable deployment;
no physical-pad input, victory, medal or save advance is claimed.
Reproducible replay and verifier: `tests/xbox/campaign-craft/`.

### Stock PC maximum terrain distance on Xbox

The default NXDK build now locks the original PC terrain adaptation
targets at 16 tiles near and 24 far (the ordinary retail upper targets,
0x41800000 and 0x41c00000 in the matching GOG executable's
0x00474DED routine). The desktop adaptive branch is unchanged;
set `RS3D_STOCK_MAX_DRAW_DISTANCE=0` for the same adaptive behavior
on Xbox. This stops slow render intervals from shortening the stock
view. It does not replace the original camera-height policy, widen
the terrain cache, remove fog, or change the Taloraan 22-tile
exception, authored cutscene overrides, or other LOD decisions.
The matching executable's 0x004D8AAF chooses the near value when
its high threshold exceeds the low threshold (the normal initialized
ordering); 24 is the separate far target, not a forced 24-tile radius
everywhere. The corresponding original zFar values are 26 and 38.

The donor-free host test `python3 tests/xbox/stock-draw-distance/check.py`
exercises the actual adaptation and projection functions in all four
flag combinations, including the far branch with ordered synthetic
thresholds, the retail default threshold ordering and Taloraan.
The fresh native owner image scanner and link passed. R97 stock-64-MiB
Xemu cold-launched the original N64 frontend into Mos Eisley.
The native test recorded the locked 16/24 distance values and an
actual original terrain view of 16 with zFar 26. The independent
read-only projection observation was private; it is not required
by the production build. All four steering directions, Pause,
Continue, subsequent steering and neutral flight to frame 390
completed, followed by normal QMP quit. No measured performance
gain or forced 24-tile radius is claimed.

### Ordinary campaign craft coverage

R94 reused one native owner build with three separate private
discs and ordinary N64 frontend replays. This was the earlier
adaptive-distance baseline; R97 separately verified the new
default fixed PC maximum. Every route entered the original
passcode and rank-0 pilot, used the actual bridge and hangar
selection, and reached the original mission's own initialization
and live updates without injecting player state:

| Mission | Allowed craft | Actual hangar slot/mask | Live player object | +LX steering updates |
|---|---|---|---:|---:|
| Nonnah (2) | A-wing (2) | 6 / 0x4 | 50 | 9 |
| Kile II (7) | Y-wing (1) | 3 / 0x2 | 47 | 8 |
| Calamari (15) | V-wing (3) | 2 / 0x8 | 41 | 4 |

The Calamari route advanced 15 normal bridge choices and the
original chapter scroller. All three mission runs verified the
actual selected craft's creation and control callbacks, native
stick decoding to 499, release, changing player and camera
poses, frame 90, and normal QMP quit. These private read-only
observations establish craft navigation and initial flight,
not secondary use, mission victory, awards, physical-controller
behavior, or performance. No game assets or private observers
are distributed.

R95 followed the ordinary Kile II selection in a separate matching
adaptive-baseline native build. Two isolated original B-button
secondary-control pulses were observed at frames 45–49 and 75–79.
The original selected Y-wing's live secondary state was in
release-mode 0; it consumed one ammo unit (20→19) and the real
game created a matching player-owned secondary object (126 at
frame 75). The independent private verifier checked the original
input, state transition, debit, post-create owner and actual final
event at frame 120 with normal QMP quit. This establishes the
original game control and allocation path, not a hit, damage,
victory or save progression.

R96: one real ordinary Mos Eisley cold launch with both passive
renderer observers (adaptive-distance baseline, dither renderer off)
completed flight, Pause/Continue, further steering and normal quit.
Independent validators reconciled 45 complete matched 30-flip
intervals. Original render-mode bytes 0/1/2/3 appeared
7,395/28,659/654/3,132 times; 3,325,314 clip-space and
294,675 screen-space source vertices were reserved with dither
requested, including 1,155,588 clip-space vertices in eight
unambiguous active-mission windows. This establishes actual
title dither demand, not that the optional native dither path
was active or that a specific visible pixel improved.
The near observer counted 542,359 quarter-near-policy inputs;
1,044 had all original corners near-outside, of which zero
survived actual native clipping. The stricter original-near
candidate therefore has no demonstrated demand in this title
route. Neither observer changes defaults or establishes a
performance result. The diagnostic-only source and raw guest
logs remain private.
