# Castle Crashers (XBLA) Recompiled

An unofficial native recompilation of the **Xbox 360 XBLA Castle Crashers**
(title `584108B7`, by The Behemoth) for **Windows, macOS and Linux**, built with
the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). The PowerPC code is
recompiled ahead of time to C++ and runs natively — no emulator, no interpreter.

It contains **no game code or assets**. You bring your own copy of the game.

## Playing

1. Download the package for your OS from [Releases](https://github.com/nvd123-YT/CastleCrashersXBLA-Recomp/releases)
   (`CastleCrashersXBLA-Recomp-v1.1.0-Windows-x64.zip`,
   `CastleCrashersXBLA-Recomp-v1.1.0-macos-arm64.zip` — contains `CastleCrashers.app`,
   `CastleCrashersXBLA-Recomp-v1.1.0-Linux-x64.tar.gz` / `-Linux-arm64.tar.gz`).
   Every runtime library (ReXGlue, SDL3, Vulkan/MoltenVK) is bundled in the download — nothing to install.
2. Point it at your own game files, either way:
   - the original **LIVE package file** (the single extensionless file from
     `Content/584108B7/000D0000/`), mounted directly, or
   - an **extracted folder** containing `default.xex` (use the bundled
     `tools/extract_game.py`, and `tools/rexglue` is included too).
3. Start it:

   ```bash
   castle_crashers --game=/path/to/package --data=/path/to/data-folder
   ```

   With [RecompLauncher](https://recomplauncher.com) this is automatic: pick
   your package once and it prepares, backs up saves, and exposes settings.

Verified package: World (XBLA) LIVE package, 146,616,320 bytes,
CRC32 `34D06D39`, SHA-256
`ed7b65a8de5a70fabd311df4e542cf21adad9a75ac568b5f0a8c404c31d41e74`;
`default.xex` SHA-256 `825e9c8cb951d62ce954901488c5b783349c98cc5c03bd08ea0739df3af5d9ad`.
Other dumps of the same title may work; the launcher checks the title ID
`584108B7` and refuses anything else loudly instead of failing mysteriously.

## Controls

Keyboard **and** controller work at the same time. Any SDL/XInput pad plugs in
or pairs at any moment and joins automatically.

| | |
|---|---|
| Move | `WASD` / left stick |
| A — jump, confirm | `Space` or `;` / A button |
| B — block, cancel | `Backspace` or `'` / B button |
| X — attack | `L` / X button |
| Y — magic | `P` / Y button |
| LB / RB (potion, bow) | `1` / `3` |
| LT / RT (shield etc.) | `Q` / `E` |
| D-pad | `Shift` + arrows |
| Back / Start | `Z` / `X` or `Enter` |

**ESC** opens the pause menu (resume, settings, quick toggles, save/restart,
quit, and a **Keyboard controls** editor — type a new key and press Enter).
**F4** opens the full settings overlay (press F4 again to close it).
`` ` `` console, `F7` achievements, `F3` debug overlay.
Click the window first: the keyboard pad reads neutral while unfocused.

## What's enhanced already

- **Enhanced resolution** — 2× draw scale by default (1×–8× in settings),
  guest video modes up to 4K, FXAA post filter, 8× anisotropic override.
- **Windowed 1280×720 by default**, fullscreen in one ESC-menu toggle.
- **Full game mode** — your own full package is reported with all license
  bits, so the trial/demo restrictions don't apply.
- **Shader cache** under your data folder (`cache/`), so later launches
  don't recompile shaders.
- Settings persist in `{data}/settings.toml`; saves under `{data}/user`.

## Roadmap

- **Save states** (`{data}/states/`, F5/F9 planned) — design in
  [docs/FEATURES.md](docs/FEATURES.md). Not in the first release; the game has
  proper saves today.
- **Restored online multiplayer** — the plan is recomp↔recomp sessions
  (Windows/macOS/Linux cross-play) using a fake-XAM/XNet session layer in the
  style of Xenia Netplay. Official Xbox Live sign-in is *not* possible from a
  PC build (360 Live auth is bound to console hardware certificates, and
  Insignia does not support Xbox 360 titles). Full analysis in
  [docs/ONLINE.md](docs/ONLINE.md).
- More: input recording/replay, screenshot hotkeys, per-title config profiles.

## Building from source

See [docs/BUILDING.md](docs/BUILDING.md). Short version: download the ReXGlue
SDK release for your OS (or build it), extract your package with the bundled
tools, then `cmake --preset <os>-<arch>` in `project/`. CI builds all three
platforms from the committed generated sources
(`-DCC_SKIP_CODEGEN=ON`) so no game files are needed to verify compilation.

## Credits and legal

Castle Crashers is by The Behemoth; Xbox and Xbox 360 are trademarks of
Microsoft. This is an unofficial fan project, not affiliated with or endorsed
by either. ReXGlue SDK is by its contributors (see its LICENSE). The already
existing [Castle-Crashers-X](https://github.com/GTTeancum/Castle-Crashers-X)
(original-Xbox port) proved this title recompiles cleanly and informed the
license-mask and input-mode choices here. No game data, saves, or extracted
assets are included in this repository or its releases — the committed
`project/generated/` is ReXGlue codegen output pinned to the `default.xex`
hash above, with no assets.
