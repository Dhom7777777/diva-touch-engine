# Credits

Portable DIVA is a fan-made app built on the work of several open-source projects.

## Portable DIVA

- The Android app: chart, mod, UI and SFX importing, and reading Project DIVA F dumps
- Project DIVA F support in the 3D engine, including F's own PS3 shaders translated to GLSL ES for Android and web

## 3D PV engine

`app/src/main/assets/pv3d/divapv.wasm` and `divapv.js` are a modified build of these projects:

- **quwerix**: [projectdiva_clone](https://github.com/a11y-74/projectdiva_clone), the 3D PV engine and its mobile shader conversion. GPL-3.0.
  The app's USM video converter (`UsmVideo.kt`) and mod database import (`ModZipImporter.kt`) also draw on it.
- **korenkonder**: [DivaGL](https://github.com/korenkonder/AFTMods), the Future Tone shaders the 3D rendering is based on.
- **RPCS3**: the F shader translator follows the rules of [RPCS3](https://github.com/RPCS3/rpcs3)'s fragment program decompiler.
- **samyuu**: [Comfy / Comfy Studio](https://github.com/samyuu/Comfy), the engine and file format code. GPL-3.0.

Changes from the original (December 2026): Project DIVA F support and a WebAssembly build.
Based on projectdiva_clone commit `d3facb08f8e5b42651368b6a23c28e373a33534a`.
The GPL-3.0 text is in `licenses/GPL-3.0.txt`.

Engine source code: https://github.com/Dhom7777777/diva-touch-engine

## Libraries

- [FFmpeg](https://ffmpeg.org): MPEG-2 video decoding (`m2vdec.wasm`), version n6.1.1, LGPL
- [GLM](https://github.com/g-truc/glm): maths library in the 3D engine
- [stb_vorbis](https://github.com/nothings/stb): Ogg Vorbis decoding in the 3D engine
- [Emscripten](https://emscripten.org): WebAssembly build tools
- [7-Zip-JBinding-4Android](https://github.com/omicronapps/7-Zip-JBinding-4Android): .7z and .rar archives
- AndroidX (Core, AppCompat, WebKit, Media3 ExoPlayer): Google

## Fonts

- [Inter](https://rsms.me/inter/) by The Inter Project Authors. SIL Open Font License 1.1.
- FOT-Rodin Pro by Fontworks

## Game content

Hatsune Miku: Project DIVA, its artwork, menus, sounds, music videos, original shaders and characters belong to
SEGA, Crypton Future Media and their respective owners. Songs belong to their creators.

This is an unofficial fan project. It is not affiliated with or endorsed by SEGA or Crypton Future Media.
