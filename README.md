# diva-touch-engine

The 3D PV engine from [Diva Touch](https://github.com/Dhom7777777/diva-touch). It's [projectdiva_clone](https://github.com/a11y-74/projectdiva_clone) by quwerix, plus Project DIVA F support and a web build.

Only the changes are in here: F models, faces, lighting, stage effects, and the F shaders ported from PS3.

## Building

You need Git, CMake and Emscripten 3.1.74.

    git clone https://github.com/a11y-74/projectdiva_clone engine
    git -C engine checkout d3facb08f8e5b42651368b6a23c28e373a33534a
    cp -r web engine/web
    bash engine/web/build.sh

`fp2glsl.py` and `gen_fmains.py` made the shaders in `FMainsGen.h`. They need `rsxdis.py`, which I lost, so they will not run right now. You do not need them to build.

## Credits

quwerix for the engine, korenkonder for [DivaGL](https://github.com/korenkonder/AFTMods), samyuu for [Comfy](https://github.com/samyuu/Comfy). Full list in [CREDITS.md](CREDITS.md).

GPL-3.0.
