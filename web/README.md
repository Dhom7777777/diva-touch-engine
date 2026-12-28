# Web build of the 3D PV player

Runs `Diva3DPvPlayer` (PortableDsc) in a browser through WebAssembly + WebGL2. You pick a PV dump folder or zip in the page; it is copied into the module's in-memory filesystem and played against the song audio.

## Install into the repo

Copy this `web/` folder into the root of `projectdiva_clone` (next to `PortableDsc/` and `engine/`).

## Build

1. Install Emscripten once: https://emscripten.org/docs/getting_started/downloads.html
   (`git clone https://github.com/emscripten-core/emsdk && cd emsdk && ./emsdk install latest && ./emsdk activate latest`)
2. Activate it in your shell: `source ./emsdk_env.sh` (Windows: `emsdk_env.ps1`).
3. From the repo root: `bash web/build.sh` (Windows: `powershell -File web\build.ps1`; needs Ninja, which emsdk ships).

The script applies `engine.patch` to the engine, configures with `emcmake`, builds, and puts `index.html`, `divapv.js` and `divapv.wasm` into `web/dist/`.

## Run

    cd web/dist && python3 -m http.server 8080

Open http://localhost:8080 in desktop Chrome or Edge, pick the dump (folder or zip), choose the chart, press **Load PV**, then **Play**.

## What the web build changes

| Area | Change |
| --- | --- |
| GL entry points | `eglGetProcAddress` instead of `dlsym` |
| Texture formats | WebGL's `WEBGL_compressed_texture_s3tc` name recognized; ETC2 transcode only when the browser exposes ETC; RGTC uploaded as decoded RGBA |
| Swizzle | WebGL2 has none: BC5 normal maps expanded to (R, G, 1, R), BC4 masks to RRRR on the CPU |
| Primitive restart | always on in WebGL2, enable/disable skipped |
| 2D layer | no shared Renderer2D: AET overlays and DSC scene fades are not drawn |
| Stage video | stubbed (`WebStageVideo.cpp`): video-textured stage parts stay blank; `movie/` is not copied in |

## Known limits

- Loading blocks the page for a while (the engine loads synchronously, the same as on Android).
- Memory: the dump is held in wasm memory; ~100-200 MB dumps are fine on desktop, phones may run out.
- Shader/texture caches live in memory and are rebuilt on every page load.
