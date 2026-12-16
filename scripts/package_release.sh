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
cp "$BUILD_DIR/$EXE" "$STAGE/"
case "$OS" in
  windows) cp "$BUILD_DIR"/*.dll "$STAGE/" 2>/dev/null || true ;;
  macos)   cp "$BUILD_DIR"/*.dylib "$STAGE/" ;;
  linux)   cp "$BUILD_DIR"/*.so* "$STAGE/" 2>/dev/null || true ;;
esac
[ -d "$BUILD_DIR/vulkan" ] && cp -R "$BUILD_DIR/vulkan" "$STAGE/"
# SDL controller mappings (kills the gamecontrollerdb.txt warning).
touch "$STAGE/gamecontrollerdb.txt"
cp "$ROOT/recomplauncher.json" "$STAGE/"
cp "$ROOT/config/settings.toml" "$STAGE/"
cp "$ROOT/README.md" "$STAGE/"
mkdir -p "$STAGE/tools" "$STAGE/docs"
cp "$ROOT/scripts/extract_game.py" "$ROOT/scripts/verify_input.py" "$STAGE/tools/"
cp "$ROOT/docs/ONLINE.md" "$ROOT/docs/FEATURES.md" "$ROOT/docs/BUILDING.md" "$ROOT/docs/DLC-UPDATE.md" "$STAGE/docs/"
# Bundled rexglue CLI for extraction at the bundle ROOT, next to the game
# libraries: its rpath ($ORIGIN/../lib in the SDK layout) only resolves
# there. Putting it in tools/ breaks loading on macOS/Linux (measured).
SDK_BIN="${REXGLUE_SDK_BIN:-}"
if [ -n "$SDK_BIN" ] && [ -f "$SDK_BIN/rexglue" ]; then cp "$SDK_BIN/rexglue" "$STAGE/"; fi
if [ -f "$SDK_BIN/rexglue.exe" ]; then cp "$SDK_BIN/rexglue.exe" "$STAGE/"; fi
# CI extracts the SDK zip with python zipfile, which strips exec bits -
# restore them or the launcher's Extract step fails with EACCES.
chmod +x "$STAGE/castle_crashers" "$STAGE/rexglue" 2>/dev/null || true
chmod +x "$STAGE"/*.dylib "$STAGE"/vulkan/lib/*.dylib 2>/dev/null || true
chmod +x "$STAGE"/*.so* 2>/dev/null || true

# BUILD-INFO: bundle inventory + hashes (claims must cite this, not memory).
(
  cd "$STAGE"
  { echo "os=$OS arch=$ARCH built=$(date -u +%FT%TZ)"; find . -type f | sort; } > BUILD-INFO.txt
  shasum -a 256 "$EXE" >> BUILD-INFO.txt 2>/dev/null || sha256sum "$EXE" >> BUILD-INFO.txt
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
