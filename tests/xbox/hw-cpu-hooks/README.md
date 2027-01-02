# Hardware timing hook control

`python3 tests/xbox/hw-cpu-hooks/verify.py` extracts the exact native `modern_Submit` and compiles it against a synthetic backend and ordered clock. It runs under O0/O2, with the legacy profiler off and on, and checks successful, empty and three individually failed submissions. A diagnostic stub is not hardware evidence. No donor data, Xbox firmware, emulator or game-specific geometry is used. The real `src/xbox/hw_profile.h` API is required.
