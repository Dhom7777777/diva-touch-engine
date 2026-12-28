$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not (Get-Command emcmake -ErrorAction SilentlyContinue)) { throw "emcmake not found: run emsdk_env.ps1 from your emsdk folder first" }
Set-Location $root
git apply --check web/engine.patch 2>$null
if ($LASTEXITCODE -eq 0) { git apply web/engine.patch } else {
  git apply --check -R web/engine.patch 2>$null
  if ($LASTEXITCODE -ne 0) { throw "engine.patch does not fit this version of projectdiva_clone" }
}
emcmake cmake -S "$root\web" -B "$root\build-web" -G Ninja -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "configure failed" }
cmake --build "$root\build-web"
if ($LASTEXITCODE -ne 0) { throw "build failed" }
Write-Host "`nDone. Serve it (wasm will not load from file://):"
Write-Host "  cd `"$root\web\dist`"; python -m http.server 8080"
Write-Host "  then open http://localhost:8080"
