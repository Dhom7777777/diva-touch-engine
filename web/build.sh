#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
command -v emcmake >/dev/null || { echo "emcmake not found: install emsdk and run 'source emsdk_env.sh' first"; exit 1; }
cd "$ROOT"
if git apply --check web/engine.patch 2>/dev/null; then
  git apply web/engine.patch
elif ! git apply --check -R web/engine.patch 2>/dev/null; then
  echo "engine.patch does not fit this version of projectdiva_clone. See README.md for the right commit."; exit 1
fi
emcmake cmake -S "$ROOT/web" -B "$ROOT/build-web" -DCMAKE_BUILD_TYPE=Release
cmake --build "$ROOT/build-web" -j
echo
echo "Done. Serve it (wasm will not load from file://):"
echo "  cd \"$ROOT/web/dist\" && python3 -m http.server 8080"
echo "  then open http://localhost:8080"
