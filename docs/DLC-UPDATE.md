# DLC and title updates

## DLC (King Pack, Necromantic Pack)

Castle Crashers on Xbox 360 had two DLC packs:

- **King Pack** (1st): the King character, weapons and animal orb.
- **Necromantic Pack** (2nd): Necromancer and Cult Minion characters plus
  weapons and animal orbs.

On Xbox 360 these were sold largely as **license-key packages**: the
characters/art largely ship inside the base game files, and owning the pack
flipped license bits the game checks (`XamContentGetLicenseMask`) to unlock
them. (On Steam/Xbox One the same content is unlockable in-game on PC.)

This recomp sets `kernel.license_mask` to all bits for your own full
package, so both packs' unlocks are enabled without any extra files.

If you have an actual DLC **content package file** from your console, the
launcher also installs it properly:

- CLI: `--dlc=<package>` (repeatable for several packs)
- Launcher window: *DLC package (optional)* field + Browse
- RecompLauncher: optional *DLC package* input, installed during prepare

Installation target (ReXGlue marketplace content layout):
`{data}/user/0000000000000000/584108B7/00000002/<package name>`, where the
game's XAM content enumeration finds it. The package header title ID must
be `584108B7`; anything else is rejected with `wrong-input dlc …`.

## Title updates

Castle Crashers received title updates on 360 (e.g. exploit fixes). Support
here has two layers, matching how ReXGlue loads a title:

1. **Data updates — supported.** `--update=<package-or-folder>` (launcher
   field *Title update (optional)*, RecompLauncher optional input) sets
   `title.update_root`, mounted read-only as the guest `update:` device.
2. **Executable patches (`default.xexp` beside `default.xex`) — detected,
   but need a recompiled variant.** An executable patch changes the XEX
   section digest; ReXGlue's `Load` refuses a digest that doesn't match the
   recompiled code (by design — running mismatched native code would crash
   unpredictably). To support a specific TU, extract the TU'd executable,
   run codegen against it as a [variant](https://docs.rexglue.com/codegen/variants/),
   and ship both variants. We don't have a TU file to build that variant
   from yet; if you have one, that's the path — the plumbing (update mount,
   launcher field, RecompLauncher input) is already in place.

Base-game pinning (SHA-256 in `scripts/verify_input.py`) means an updated
`default.xex` is reported as a different revision rather than silently
miscompiled — same rule as the Iron Man playbook.
