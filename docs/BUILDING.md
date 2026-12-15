# Building

You need: CMake 3.25+, Ninja, Clang (20+ Linux, Apple Clang 17+ macOS,
22+ Windows via Visual Studio), and your own Castle Crashers files.

## Quick path (prebuilt SDK + your game files)

1. Download the ReXGlue SDK release for your OS from
   [rexglue-sdk releases](https://github.com/rexglue/rexglue-sdk/releases)
   (v0.15.0 used here) and unzip it, e.g. `tools/sdk/mac-arm64/`.
   macOS needs no LunarG Vulkan SDK with the release package (loader +
   MoltenVK are bundled in it).
2. Extract your package (optional — the game also mounts the LIVE file
   directly at runtime; extraction is needed for codegen):

   ```bash
   tools/rexglue vfs dump <LIVE_PACKAGE> game/extracted
   # or: python3 scripts/extract_game.py <LIVE_PACKAGE> game/extracted
   ```

   `project/castle_crashers_manifest.toml` expects the XEX at
   `../game/extracted/default.xex` relative to `project/`.
3. Verify input, then build:

   ```bash
   ./castle_crashers --verify --game=<path>   # after first build
   cd project
   cmake --preset mac-arm64 -DCMAKE_PREFIX_PATH=$PWD/../tools/sdk/mac-arm64
   cmake --build --preset mac-arm64-debug     # or win-amd64 / linux-arm64 ...
   ```

Presets: `win-amd64`, `win-arm64`, `linux-amd64`, `linux-arm64`,
`mac-amd64`, `mac-arm64` (build presets append `-debug/-release/
-relwithdebinfo`). The first build runs `rexglue codegen` (3663 functions
for this title, ~17 MB generated C++) then compiles.

## No game files? (CI path)

`project/generated/` is committed (pinned to `default.xex` SHA-256
`825e9c8c…`). Configure with `-DCC_SKIP_CODEGEN=ON` to compile the
committed generated sources on any OS without an XEX — this is what
`.github/workflows/build.yml` does on Windows/macOS/Linux runners.
Developer builds must leave it OFF so codegen tracks your XEX.

## Packaging a release

`scripts/package_release.sh <build-dir> <os> <arch> <out.tar.gz|.zip>`
assembles the flat bundle RecompLauncher expects (**top-level files, no
wrapper folder** — a lesson from the Iron Man playbook): executable,
every SDK runtime library next to it, `vulkan/` loader folder,
`recomplauncher.json`, `tools/` (rexglue CLI + extract/verify scripts),
`config/settings.toml`, `README.md`. Then it audits library resolution:

- macOS: `scripts/audit_macos.sh` — every `@rpath`/`@executable_path`
  dependency of the exe and dylibs resolves inside the bundle; no absolute
  `/Users/...` paths (the classic DLL-packaging failure).
- Linux: `scripts/audit_linux.sh` — `ldd` clean, glibc ceiling recorded in
  `BUILD-INFO.json`.
- Windows: `scripts/audit_windows.ps1` — `dumpbin /dependents` vs bundled
  DLLs.

Run the bundle from a *moved* folder (with spaces) and run
`castle_crashers --verify --game=...` plus a `--perf.exit_after_frames`
smoke run before shipping. Saves/settings/logs/cache always go to the
`--data` folder, never next to the exe in a release.
