#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
ZIG_VERSION="0.12.0-dev.1286"
TOOL_DIR="${BINDER_TOOL_DIR:-.build-tools}"
if [[ ! -x "$TOOL_DIR/node_modules/@oven/zig-linux-x64/zig" ]]; then
  mkdir -p "$TOOL_DIR"
  npm install --prefix "$TOOL_DIR" --no-audit --no-fund "@oven/zig-linux-x64@$ZIG_VERSION" >/dev/null
fi
ZIG="$TOOL_DIR/node_modules/@oven/zig-linux-x64/zig"
"$ZIG" rc app.rc app.res
"$ZIG" build-exe \
  src/main.c src/config.c src/stats.c src/input.c src/scanner.c src/report_overlay.c src/report_watcher.c src/ocr.c src/winrt_ocr.c src/ui.c third_party/cjson/cJSON.c \
  app.res \
  -target x86_64-windows-gnu \
  -O ReleaseSmall \
  -lc -luser32 -lgdi32 -lshell32 -lcomctl32 -lole32 -luuid -lcomdlg32 \
  --subsystem windows \
  -femit-bin=RussiaOnlineBinder.exe
cp RussiaOnlineBinder.exe RussiaOnlineBinder-4.6.1.exe
printf 'Built: %s\n' "$(pwd)/RussiaOnlineBinder.exe"
