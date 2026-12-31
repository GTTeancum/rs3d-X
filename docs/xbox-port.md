# Original Xbox port: development checkpoint

This fork targets the original 64 MiB Xbox with NXDK, not a Windows emulator
or a later Xbox. Keep the upstream standalone decompilation as the gameplay
implementation. Implement only the platform services and display/input
interfaces needed on the target.

## Current reproducible checkpoint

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
  The thread unit still needs the actual Xbox thread/semaphore boundary.
  The donor-free upstream image-layout audit passes with 3,021 data, 1,045
  function and 119 library pointers. This is not a native game link.

With the verified NXDK and LLVM command-line tools on PATH:

```sh
bash tests/xbox/check-aliases.sh
bash tests/xbox/check-global-memory.sh
```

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
