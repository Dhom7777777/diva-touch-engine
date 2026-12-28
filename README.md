# diva-touch-engine

The 3D PV part of [Diva Touch](https://github.com/Dhom7777777/diva-touch), not the whole app.

It uses the 3D renderer from quwerix's [projectdiva_clone](https://github.com/a11y-74/projectdiva_clone). I added Project DIVA F support: models, faces, lighting, stage effects and shaders ported from PS3.

## Build

Needs Git, CMake and Emscripten 3.1.74. Use a PC, not your phone.

    git clone https://github.com/Dhom7777777/diva-touch-engine
    cd diva-touch-engine
    git clone https://github.com/a11y-74/projectdiva_clone engine
    git -C engine checkout d3facb08f8e5b42651368b6a23c28e373a33534a
    cp -r web engine/web
    bash engine/web/build.sh
    bash web/build_m2vdec.sh

`fp2glsl.py` and `gen_fmains.py` don't work right now because I lost `rsxdis.py`. Doesn't matter for building.

## Credits

- quwerix: 3D renderer
- korenkonder: [DivaGL](https://github.com/korenkonder/AFTMods), the FT shaders
- samyuu: [Comfy](https://github.com/samyuu/Comfy)

Everyone else is in [CREDITS.md](CREDITS.md).

GPL-3.0
