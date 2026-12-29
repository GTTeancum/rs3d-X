# Running

## The standalone EXE

Copy `Rogue Squadron RE.exe` into the game's folder (the one with `BUNDLE.000` and `DATA`) and start it. Useful switches
and environment variables:

| | |
|---|---|
| `-v d3d11`, `-v d3d12`, `-v opengl`, `-v vulkan` | the renderer (`RE_MODERN_RENDERER`; the Android app has Vulkan and OpenGL ES); also on the video page of the options |
| `RE_WINDOWED=1` | start in a window; Alt+Enter or F11 switches between window and full screen |
| `RE_LEVEL=N` | straight into mission N (1..19) |
| `RE_LEVEL_SELECT=1` | straight to level select with the last pilot |
| `RE_NO_INTRO=1` | no intro movie or opening logos |
| `RE_RT_DEBUG=1..4` | show how the modern renderer lights the picture: `1` by light source, `2` without terrain, `3` what darkens it, `4` shadows and ambient occlusion alone |

## Controls on a gamepad

The default controls on the Steam Deck and other pads, after Luke's layout of the N64 version. Most can be changed on the joystick page of the options (not pause and the D-pad views); its "defaults" button brings them back.

| | in flight | | in flight |
|---|---|---|---|
| left stick | pitch and turn | right stick | look around; click: look back while held |
| right trigger | thrust, by how far it is pulled; snowspeeder: right air brake | left trigger | brake, likewise; snowspeeder: left air brake |
| A | boost | X | primary weapon |
| B | secondary weapon (tow cable) | Y | special (S-foils) |
| RB | hold to roll | LB | link weapons |
| D-pad up | behind | D-pad left | close behind |
| D-pad right | cockpit, and back | Start (Menu) | pause |

In the snowspeeder a trigger pulled half way opens that air brake for a tight turn; A gives it speed. In the menus: stick or D-pad, A and Start select, B goes back. A pilot's name needs a keyboard (on the Deck Steam + X). A pad may be plugged in at any time.

"Force Feedback" on the joystick page is the pad's rumble; it is on unless the pilot turns it off. The Steam Controller of 2015 only
rumbles through Steam, and its gyro is not read (set it up in Steam to move the stick).

### Gyro

"Gyro" on the joystick page steers by tilting the pad, on top of the stick: Low turns the ship as far as the pad, Mid twice and High
three times as far, never faster than the stick could. The box below it ("Gyro always on") limits it to while a button on the
back of the pad (PADDLE: Steam Deck, Steam Controller of 2026, Xbox Elite) or the left stick (L CLICK) is pressed, or to while it is
not. The stick's click also does what the pilot has put on it. On Android the phone's own sensor is used while no pad with one is connected. `GyroInvert` = 1 in
`rogue_re.ini` turns up and down round.

Steam puts a pad of its own without a gyro in front of the real one, and tells SDL to hide the real one with
`SDL_GAMECONTROLLER_IGNORE_DEVICES`. The game takes that back by itself when Gyro is on at its start, so no launch option is needed:
the buttons still come from Steam's pad and only the gyro from the real one. After turning Gyro on for the first time under Steam the
game has to be started again.

## VR

`-vr` (or `RE_VR=1`, or `VR = 4 01 00 00 00` in `rogue_re.ini`) shows the game in a headset through OpenXR. For 64-bit Windows and
Linux, drawn with Vulkan whatever the video page says. The headset's software has to run and be the computer's OpenXR runtime
(SteamVR: Settings, OpenXR). On Windows, when that one has no headset, the other installed runtimes are tried in turn, unless
`XR_RUNTIME_JSON` names one. Without a headset the game starts as always, and `rogue_re.log` says why.

In a mission the head looks around from the game's camera, also from inside the cockpit; the ship is flown with the headset's
controllers, a pad or the keyboard. The gauges lie on the cockpit's screens, or stand ahead of the ship, and the sight is as far away
as what it aims at. Mission select, the hangar and the cutscenes are around the player as well; the opening starts on the screen and
grows out of it. The menus and videos are on a screen in the room. The window shows what one eye sees. `VRScale` = 200 (percent, 10 to
1000) makes the world twice as large.

The headset's controllers are a gamepad to the game, with the layout above. Where they have no bumpers, the grips are LB and RB,
when squeezed firmly: only holding the controller does nothing. Index
and Touch have only two buttons on each hand, which are in flight:

| | left | right |
|---|---|---|
| A (Touch: X on the left) | boost | primary weapon |
| B (Touch: Y on the left) | special (S-foils) | secondary weapon (tow cable) |
| trackpad, pressed hard (Index) | pause | cockpit, and back |

In the menus right A selects and right B goes back. A changed binding on the joystick page is kept. In the
menus a controller is also a laser pointer, its trigger clicks, and a keyboard comes up where a name is typed.

Everything is drawn twice. When the graphics card cannot keep up with the headset, antialiasing, ambient occlusion and lighting are
turned down until the game ends or a picture option is changed; what is saved stays as chosen (`vr: ... limit` in `rogue_re.log`).

The Android app does the same on a headset that runs it itself: VR is on by itself there, without the controls on the screen. Played on
a Steam Frame; on a PC it has only run with a stand-in for a headset. `VR = 4 00 00 00 00` turns it off.

## On Android

At its first start the app takes the game from Steam if it is installed on the same device, as on a Steam Frame. Otherwise it asks for it.

Without a gamepad connected, the missions show one on the screen: a stick on the left (it starts where the thumb goes down), the
buttons on the right, the views at the top left and pause at the top right. A finger that moves in the middle of the screen looks
around. The names on the buttons say what they do by the pilot's joystick controls; one without a use is not there. To change them, tap
a control on the joystick page of the options and then a button on the screen ("none" clears it). A gamepad uses the same controls.
The menus take taps. "On-screen Controls" on the joystick page of the options turns them off.

The app shows the system's keyboard for a pilot's name and for passcodes. The back button is Escape. A debuggable build, which the
one of [Building](building.md#android) is, takes the `RE_*` switches from the command line, and keeps `rogue_re.log` with its saves:

```sh
adb shell am start -n org.rs3d.game/.SetupActivity -e RE_LEVEL 3
adb shell run-as org.rs3d.game cat files/game/rogue_re.log
```

## Under Wine, for development

```sh
tools/setup_wine.sh                    # once; idempotent
tools/run_game.sh                      # original EXE with rogue_re.dll (patches the EXE copy if needed)
tools/run_game.sh --standalone         # the standalone EXE (RE_EXE=<path>, default build-exe/)
tools/run_game.sh --original           # unmodified EXE
tools/run_game.sh --timeout 100 --shot 90      # unattended: kill after 100 s, screenshot at 90 s
tools/run_game.sh --standalone --level 2       # straight into mission 2 (RE_LEVEL; --level-intro N: its cutscene first)
tools/run_game.sh --standalone --no-intro      # no intro movie or opening logos (RE_NO_INTRO)
tools/run_game.sh --standalone --level-select  # straight to level select with the last pilot (RE_LEVEL_SELECT)
RE_DISABLE=HighScores_Load tools/run_game.sh   # one hook off (original code); RE_DISABLE=all for every hook
```

The game runs in a normal window; `--original` goes full screen, so it runs inside a Wine virtual desktop. Each run writes `work/logs/<date>-<mode>.*`:

| File | Content |
|---|---|
| `.wine.log` | Wine stderr (`WINEDEBUG=-all` unless you set it) |
| `.game.log` | the game's own debug log (enabled by env `ROGUE_ENABLE_LOGFILE`) |
| `.re.log` | rogue_re.dll: hooks installed, messages from `re_Log` |
| `.<N>s.png` | screenshots from `--shot` |

### What the original EXE needs from Wine

- Registry (`tools/rogue.reg`): `Driver=D3D`, `VDEVICE=DirectDraw HAL` (wined3d's device
  name), `SoundCard=TRUE`, `CD Path=D:\`. The game is 32-bit, so under a WoW64 prefix
  the key is `HKLM\SOFTWARE\Wow6432Node\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0`.
- CD check (`FUN_004ec466`, runs because the flag at 0x0060DB0C is 1): `CD Path` must be a
  CD-ROM drive (`HKLM\Software\Wine\Drives d:=cdrom`), `<CD>\Rogue\Data\bundle.000` must
  **not** open for writing (the game uses `fopen(...,"w")`, which would truncate it: the
  mirror in `work/cd` is read-only), the volume label must start `ROGUE_1_00`
  (`work/cd/.windows-label` = `ROGUE_1_000`), and `rogue\images\zScrnWipePageflip.TGA`
  (inside `DATA\BUNDLE.001`) must be 0xB00000 bytes. Game data is then read from `D:\Rogue\Data\`.
- Game log: the game appends to `<NAME>.LOG` in its cwd if env `<NAME>_ENABLE_LOGFILE` is
  set; NAME is the EXE name cut at the first space or dot (`ROGUE`, `ORIGINAL`).
- `PlayerProfiles\` must exist (installer-created) or high scores cannot be saved.
