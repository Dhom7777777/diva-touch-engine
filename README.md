# DivaTouch Engine Patches

My Project DIVA F support and WebAssembly build for
[projectdiva_clone](https://github.com/a11y-74/projectdiva_clone) by quwerix.

This repo only has the changes. The base engine is downloaded from his repo when you build.

## What it adds

- Project DIVA F models, faces, lighting and stage effects
- F shaders translated from the PS3 version
- WebAssembly / WebGL2 build

## Build

Needs Git, CMake and Emscripten 3.1.74. `web/engine.patch` has the changes to his files.

    git clone https://github.com/a11y-74/projectdiva_clone engine
    git -C engine checkout d3facb08f8e5b42651368b6a23c28e373a33534a
    cp -r web engine/web
    bash engine/web/build.sh

The video decoder (`m2vdec`) steps are in `original-build-workflow.yml`.

## Credits and license

Built on work by quwerix, korenkonder (DivaGL) and samyuu (Comfy). See [CREDITS.md](CREDITS.md).
GPL-3.0, see [LICENSE](LICENSE).
