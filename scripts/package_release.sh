#!/usr/bin/env bash
# Assemble a flat RecompLauncher release bundle (top-level files, NO wrapper
# folder) from a build directory, then audit library resolution.
#
# Usage: scripts/package_release.sh <build_dir> <os> <arch> <out_file>
#   <build_dir>  dir containing castle_crashers[.exe] + runtime libraries
#                (e.g. project/out/build/mac-arm64/Release)
#   <os>         windows | macos | linux
#   <arch>       amd64 | arm64
#   <out_file>   .zip (windows/macos) or .tar.gz (linux)
set -euo pipefail

BUILD_DIR="${1:?build dir}"; OS="${2:?os}"; ARCH="${3:?arch}"; OUT="${4:?out file}"
case "$OUT" in /*) ;; *) OUT="$PWD/$OUT" ;; esac
case "$BUILD_DIR" in /*) ;; *) BUILD_DIR="$PWD/$BUILD_DIR" ;; esac
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STAGE="$(mktemp -d)"; trap 'rm -rf "$STAGE"' EXIT

EXE="castle_crashers"
[ "$OS" = windows ] && EXE="castle_crashers.exe"
EXE_REL="$EXE"
if [ "$OS" = macos ]; then
  # macOS ships as CastleCrashers.app (RecompLauncher runs the program its
  # Info.plist names); libraries live beside the exe in Contents/MacOS so
  # the SDK's @executable_path rpaths resolve unchanged.
  APP="$STAGE/CastleCrashers.app"
  MACOS_DIR="$APP/Contents/MacOS"
  mkdir -p "$MACOS_DIR"
  cp "$BUILD_DIR/$EXE" "$MACOS_DIR/"
  cp "$BUILD_DIR"/*.dylib "$MACOS_DIR/"
  [ -d "$BUILD_DIR/vulkan" ] && cp -R "$BUILD_DIR/vulkan" "$MACOS_DIR/"
  touch "$MACOS_DIR/gamecontrollerdb.txt"
  EXE_REL="CastleCrashers.app/Contents/MacOS/$EXE"
  cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key>
  <string>castle_crashers</string>
  <key>CFBundleIdentifier</key>
  <string>com.github.nvd123yt.castlecrashersxblarecomp</string>
  <key>CFBundleName</key>
  <string>Castle Crashers Recompiled</string>
  <key>CFBundleShortVersionString</key>
  <string>1.1.0</string>
  <key>LSMinimumSystemVersion</key>
  <string>13.3</string>
  <key>NSHighResolutionCapable</key>
  <true/>
</dict>
</plist>
PLIST
else
  cp "$BUILD_DIR/$EXE" "$STAGE/"
  case "$OS" in
    windows) cp "$BUILD_DIR"/*.dll "$STAGE/" 2>/dev/null || true ;;
    linux)   cp "$BUILD_DIR"/*.so* "$STAGE/" 2>/dev/null || true ;;
  esac
  [ -d "$BUILD_DIR/vulkan" ] && cp -R "$BUILD_DIR/vulkan" "$STAGE/"
  # SDL controller mappings (kills the gamecontrollerdb.txt warning).
  touch "$STAGE/gamecontrollerdb.txt"
fi
cp "$ROOT/recomplauncher.json" "$STAGE/"
# NOTE: no settings.toml in the bundle root - it would replace the player's
# on every update (RecompLauncher guide). Defaults are written on first
# start by the launcher/prepare step into {data}/settings.toml instead.
cp "$ROOT/README.md" "$STAGE/"
mkdir -p "$STAGE/tools" "$STAGE/docs"
cp "$ROOT/scripts/extract_game.py" "$ROOT/scripts/verify_input.py" "$STAGE/tools/"
cp "$ROOT/docs/ONLINE.md" "$ROOT/docs/FEATURES.md" "$ROOT/docs/BUILDING.md" "$ROOT/docs/DLC-UPDATE.md" "$STAGE/docs/"
# Bundled rexglue CLI for extraction at the bundle ROOT, next to the game
# libraries: its rpath ($ORIGIN/../lib in the SDK layout) only resolves
# there. Putting it in tools/ breaks loading on macOS/Linux (measured).
SDK_BIN="${REXGLUE_SDK_BIN:-}"
REX_DEST="$STAGE"
[ "$OS" = macos ] && REX_DEST="$MACOS_DIR"
if [ -n "$SDK_BIN" ] && [ -f "$SDK_BIN/rexglue" ]; then cp "$SDK_BIN/rexglue" "$REX_DEST/"; fi
if [ -f "$SDK_BIN/rexglue.exe" ]; then cp "$SDK_BIN/rexglue.exe" "$REX_DEST/"; fi
# CI extracts the SDK zip with python zipfile, which strips exec bits -
# restore them or the launcher's Extract step fails with EACCES.
find "$STAGE" \( -name castle_crashers -o -name rexglue -o -name '*.dylib' -o -name '*.so*' \) -type f -exec chmod +x {} + 2>/dev/null || true

# BUILD-INFO: bundle inventory + hashes (claims must cite this, not memory).
(
  cd "$STAGE"
  { echo "os=$OS arch=$ARCH built=$(date -u +%FT%TZ)"; find . -type f | sort; } > BUILD-INFO.txt
  shasum -a 256 "$EXE_REL" >> BUILD-INFO.txt 2>/dev/null || sha256sum "$EXE_REL" >> BUILD-INFO.txt
)

case "$OS-$ARCH" in
  macos-*)  "$ROOT/scripts/audit_macos.sh" "$STAGE" ;;
  linux-*)  "$ROOT/scripts/audit_linux.sh" "$STAGE" ;;
  windows-*) pwsh -NoProfile -File "$ROOT/scripts/audit_windows.ps1" -Dir "$STAGE" ;;
esac

mkdir -p "$(dirname "$OUT")"
if [ "${OUT##*.}" = "zip" ]; then
  (cd "$STAGE" && zip -qr "$OUT" .)
else
  tar -czf "$OUT" -C "$STAGE" .
fi
echo "packaged: $OUT ($(du -h "$OUT" | cut -f1))"
ls -la "$STAGE"
