# diva-touch-engine

3D PV engine for [Diva Touch](https://github.com/Dhom7777777/diva-touch).

It's quwerix's [projectdiva_clone](https://github.com/a11y-74/projectdiva_clone) with Project DIVA F support added, so F models, faces, lighting, stage effects and the PS3 shaders. Also runs in a browser.

This repo is just my changes, you need his engine to build it.

## Build

Get Git, CMake and Emscripten 3.1.74, then:

    git clone https://github.com/a11y-74/projectdiva_clone engine
    git -C engine checkout d3facb08f8e5b42651368b6a23c28e373a33534a
    cp -r web engine/web
    bash engine/web/build.sh

I lost `rsxdis.py`, so the scripts that made `FMainsGen.h` don't run right now. You can still build without it.

## Credits

- quwerix for the engine
- korenkonder for [DivaGL](https://github.com/korenkonder/AFTMods)
- samyuu for [Comfy](https://github.com/samyuu/Comfy)

Rest is in [CREDITS.md](CREDITS.md). GPL-3.0.
