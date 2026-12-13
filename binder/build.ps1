$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$zigVersion = "0.12.0-dev.1286"
$toolDir = Join-Path $PSScriptRoot ".build-tools"
$zig = Join-Path $toolDir "node_modules/@oven/zig-win32-x64/zig.exe"
if (-not (Test-Path $zig)) {
  New-Item -ItemType Directory -Force -Path $toolDir | Out-Null
  npm install --prefix $toolDir --no-audit --no-fund "@oven/zig-win32-x64@$zigVersion" | Out-Null
}
& $zig rc app.rc app.res
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $zig build-exe `
  src/main.c src/config.c src/input.c src/ui.c third_party/cjson/cJSON.c `
  app.res `
  -target x86_64-windows-gnu `
  -O ReleaseSmall `
  -lc -luser32 -lgdi32 -lshell32 -lcomctl32 -lole32 -luuid `
  --subsystem windows `
  -femit-bin=RussiaOnlineBinder.exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Built: $(Join-Path $PSScriptRoot 'RussiaOnlineBinder.exe')"
