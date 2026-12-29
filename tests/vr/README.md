# VR without a headset

`tests/vr/run.sh [BUILD]` needs a finished 64-bit Linux build. `t_eyes.c` checks the matrices of `src/vr/vr.c` against the plain way from
a point in the room to each eye's picture, and that the game leaves out nothing that an eye sees. Then the game itself runs with
`runtime.c`, a stand-in for the headset's software: menus, and missions with a head that looks all around. It stops at the first call in
the wrong order, and at a picture that was not drawn for the place the eyes had. No window, no sound; the second part needs the game (`GAME`).
