# Native HD surface qualification (not the game)

Builds a self-contained original-Xbox program with no game assets. It uses the project's normal TL shader, packed vertex upload, depth-tested triangles and NV2A driver. Its only raster test shim selects the physical mode/target and expands the scissor ceiling; it does not scale a completed image. The 640×480 shipping path and user's installed SDK are not edited.

1. On a separately owned stock 64 MiB test machine, select NTSC+HDTV AV pack and enable 720p through normal configuration; never modify an owner's EEPROM to obtain a passing test. A copied, independently configured test machine is sufficient. This binary does not write configuration. Record the encoder mask, result from XVideoListModes, and XVideoSetMode status; a non-supported setup returns a precise failure rather than 480p.
2. With pinned NXDK 112f0f4 and its supported compiler selected, set NXDK_DIR and run `bash tests/xbox/native-hd720/build-native.sh /new/private/output`. The private SDK wrapper includes the installed, hash-checked pbkit source next to project-owned explicit-slot and read-only ring receipt leaves. Never copy SDK implementation into a release. No externally supplied archives or music are required.
3. Observe the mapped `xbox_hd720_receipt` (42 little-endian u32), `xbox_hd720_trace` (8×8 u32), `xbox_hd720_failure` (8 u32). Capture-ready is receipt[39] = 0x48444642 for 15 guest seconds. At this point, freeze through the authorized emulator monitor, read PCRTC_START at 0xFD600800 masked to 26 bits, require equality to receipt[35], and export exactly 3,686,400 bytes from that active color physical address. Resume for normal retirement, a verified hand-off to the separately allocated debug framebuffer and normal renderer shutdown. Verification accepts no expected value as a replacement for observed CRT bytes. Shader-tested edge geometry includes eight alternated 1-native-pixel stripes beyond (640,480), a 1-pixel horizontal line, the native bottom-right pixel, and overlapping true depth-tested rectangles.
4. `python3 tests/xbox/native-hd720/verify.py ready-receipt.bin failure.bin trace.bin --phase ready --frame captured-bgra.bin --crt-bus 0x...`. Repeat with final receipt and `--phase pass`. A valid XISO/native link is not a successful guest test. This fixture does not measure FPS or prove a game/physical console run.

## Receipt map

|Index|Meaning|
|---|---|
|0–3|magic 0x48443732, protocol 1, actual XVideo encoder flags, actual native-mode listing|
|4–9|mode set succeeded; actual width, height, bpp, refresh, physical pages|
|10–11|available pages before mode change and after SDK/render initialization|
|12–19|color pitch, Z pitch, color slot bytes, triple color allocation bytes, depth allocation bytes, debug allocation bytes, number of extra buffers, SDK color count|
|20–25|debug, depth, primary0/1/2 physical buses; initial CRT bus|
|26–34|issued shows, positively retired *distinct* scanouts, current pixels checked, selected pixels checked, prior scanout pixels preserved during subsequent rendering, partial-visible COW copies, whole-visible remaps with no copy, in-place updates, genuine 2-triangle rectangles|
|35–41|final selected bus, retirement VBL, positive handoff to debug, clean shutdown, phase, SDK color and depth format|

Terminal ready counts are 8/8 real retirements, 7,372,800 current and selected pixels apiece, 6,451,200 prior, 2 partial COW copies, 1 full visible remap, 5 in-place writes and 51 genuine rectangular TL draws (102 triangles). Capture-ready is not final teardown. Trace per frame: logical picture, physical slot, CRT bus, prior producer, new producer, new consumer, prior VBL and positive retirement VBL. Failure: code, frame, x, y, observed, expected, CRT, prior phase. TEST_FAIL=0x4641494c, TEST_PASS=0x50415353. Code 11 means native mode not listed/selected, not that the fixture validated 720p.
