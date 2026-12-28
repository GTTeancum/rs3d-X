# Gyro, rumble and the joystick page

`tests/pad/run.sh [BUILD...]` links `t_pad.c` to finished Linux builds and gives them pads of SDL's own making: a pad of Steam's
without a gyro and the real one that Steam hides. It checks that rumble reaches the pad and follows the pilot's setting, how far and
which way the gyro turns the ship, and that the changed joystick page is whole (with the game's page, `PAGE`). No window, no sound.
