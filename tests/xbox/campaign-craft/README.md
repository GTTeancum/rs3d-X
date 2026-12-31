# Original campaign craft selection and flight tests

These optional ordinary-controller replays exercise the original N64 frontend and the real craft selected by the game. They do not set the menu, level, pilot, ship, aim, position, or objective state. They are not claim of mission victory or a physical-controller test.

For a fresh private owner disc, build with `RS3D_N64_FRONTEND=1 RS3D_BOOT_SILENT=1 RS3D_TEST_PAD_REPLAY=1 RS3D_TEST_PROGRESS=1`, and stage the selected `.pad` file as `RS3D_TEST_PAD.TXT` beside the XBE. Use a disposable HDD snapshot. Only the optional replay/progress defines enable the observations; normal builds contain no test controls or witnesses. Keep all owner executables, game assets, generated images, builds and raw guest logs private.

Corellia: use `corellia-speeder.pad`. The real wheel enters the original passcode, then the rank-0 pilot takes three ordinary RIGHT actions from the first level. The real hangar must display and reject the unavailable Y-wing, return to the allowed snowspeeder, then enter flight. The QMP supervisor must wait for `TEST PAD REPLAY event 25 ended after [1-9][0-9]* samples` and quit normally. Verify the recorded guest text with `python3 verify-corellia.py GUEST_LOG --plan STAGED_PAD --supervisor SUPERVISOR_LOG`. Partial output, selection only, and manufactured log records are not successful flight tests.
