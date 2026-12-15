# Features — status and designs

## Shipped in the first build

- **Enhanced resolution:** `gpu.resolution_scale_x/y` (default 2×2) with the
  SDK's Vulkan/D3D12 Xenos driver; measured on macOS: guest packet
  1280×720 drawn scaled to 2560×1440. Guest video modes to 4K
  (`ui.video_mode_*`), FXAA swap post-effect, anisotropic override 4 (8×).
  Note the playbook caveat: measure per title — if a future title fixes its
  own render-target size, resolution scale may warn and no-op.
- **Windowed default** 1280×720 16:9 (`ui.fullscreen=false`), toggle in the
  ESC menu or RecompLauncher.
- **Keyboard + controller input:** `hid.mnk_mode=true` *without*
  passthrough (passthrough stops the keyboard pad counting as a connected
  controller and the game ignores it — measured). 25 remappable
  `hid.keybind_*` bindings, editable in the ESC menu, saved to
  `{data}/settings.toml`.
- **ESC pause menu** (custom overlay): resume, open all-settings (F4),
  live quick toggles (vsync/mute/keyboard-pad/fullscreen), keyboard
  controls editor, save & restart, restart, quit. Actions are deferred to
  `OnClose` — opening another overlay from inside `Draw()` crashed the
  settings overlay (fixed and verified).
- **Full-game license mode:** `kernel.license_mask` all bits for the
  player's own full package (kills trial/demo restrictions).
- **User game files:** the original LIVE/STFS package mounts directly via
  `title.game_root` (verified: boots and runs frames from the untouched
  file), or an extracted folder. `--verify`/`--prepare` check magic +
  title ID `584108B7`; pipeline pins package SHA-256 `ed7b65a8…` and
  `default.xex` SHA-256 `825e9c8c…` like the Iron Man playbook requires.
- **Shader cache** in `{data}/cache` (SDK default would keep none).

## Save states — design (planned, not shipped)

Recomp ≠ emulator, so there is no emulator core to snapshot. A save state
here means:

1. Suspend guest threads at a frame boundary (hook the frame pacing in the
   title's main loop; ReXGlue exposes guest memory via `TitleRuntime`).
2. Serialize: all writable guest regions (the existing Castle-Crashers-X
   host harness already hashes/writes writable guest regions per frame for
   its oracle checks — same enumeration), PPC contexts of guest threads,
   timers/clock offsets, and file positions of open guest files.
3. GPU/Xenos state is *not* serialized: on load, force full resource
   re-creation (texture cache flush) and let the title redraw.
4. Store under `{data}/states/slot{n}.ccstate` with the inputs/settings
   fingerprint; F5 save / F9 load planned, also in the ESC menu.

Risks: guest threads blocked in kernel waits, audio mixer clock, and any
title code that caches host pointers derived from guest addresses (none —
guest addresses are stable in ReXGlue's mapping). Fallback if full states
prove fragile: "checkpoint saves" written through the game's own save path.
RecompLauncher already reserves `{data}/states` in `saves`.

## Known issues (measured, macOS debug build)

- Two optional shader files the title probes (`game:\shaders\SobelEdge.xpu`,
  `VertexColorFillPS.xpu`) are absent from the package; the title continues
  without them (frames run). Watch for missing Sobel/post effects.
- SDK shutdown race: with `--perf.exit_after_frames`, the Vulkan GPU
  command thread can abort (`command_processor.cpp` unreachable) during
  title unload, after the frame limit is reached. Nondeterministic;
  CI smoke tests use `--gpu.driver=null` to avoid it. Report upstream.
- `gamecontrollerdb.txt` missing warning if the SDL mappings file is not
  next to the executable (bundled in releases).
