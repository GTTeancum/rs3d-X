#!/usr/bin/env bash
# Apply a bounded shutdown wait to the pinned SDK's Xbox SDL2 audio backend.
# No fake hardware progress: the semaphore is still required during playback.
set -euo pipefail
: "${NXDK_DIR:?Select the pinned NXDK checkout}"
python3 - "$NXDK_DIR/lib/sdl/SDL2/src/audio/xbox/SDL_xboxaudio.c" <<'PY'
import sys,pathlib
p=pathlib.Path(sys.argv[1]);s=p.read_text()
old='    SDL_SemWait(_this->hidden->playsem);'
new='''    /* The audio IRQ may stop while the host or device shuts down.
       Wait for a real completion during playback, but let the SDL close
       join its worker even when there is no next hardware IRQ. */
    while (!SDL_AtomicGet(&_this->shutdown)) {
        if (SDL_SemWaitTimeout(_this->hidden->playsem, 20) == 0)
            break;
    }'''
if new in s:print('NXDK SDL2 shutdown wait already prepared.')
elif s.count(old)==1:p.write_text(s.replace(old,new));print('Prepared bounded NXDK SDL2 audio shutdown.')
else:raise SystemExit('Unexpected SDL2 Xbox audio backend; refusing to patch.')
PY
