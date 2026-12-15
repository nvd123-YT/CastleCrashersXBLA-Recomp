#!/usr/bin/env python3
"""Extract a Castle Crashers Xbox 360 LIVE/STFS package using the bundled
ReXGlue `rexglue vfs dump` tool (tools/rexglue next to this script's repo
root, or $REXGLUE, or on PATH). Runtime does not need extraction - the game
mounts the package file directly - but codegen needs default.xex on disk.

Usage: extract_game.py <LIVE_PACKAGE> <output_folder>
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path


def find_rexglue() -> str:
    env = os.environ.get("REXGLUE")
    if env:
        return env
    here = Path(__file__).resolve()
    for candidate in (
        here.parent.parent / "rexglue",
        here.parent.parent / "rexglue.exe",
        here.parent.parent / "tools" / "rexglue",
        here.parent.parent / "tools" / "rexglue.exe",
    ):
        if candidate.exists():
            return str(candidate)
    found = shutil.which("rexglue")
    if found:
        return found
    print(
        "error: rexglue CLI not found. Download the ReXGlue SDK release for "
        "your OS from https://github.com/rexglue/rexglue-sdk/releases and "
        "put its bin/rexglue in tools/, or set REXGLUE=<path>.",
        file=sys.stderr,
    )
    sys.exit(2)


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    source, dest = sys.argv[1], sys.argv[2]
    tool = find_rexglue()
    result = subprocess.run([tool, "vfs", "dump", source, dest])
    if result.returncode == 0:
        xex = Path(dest) / "default.xex"
        print(f"extracted to {dest}; default.xex present: {xex.exists()}")
    return result.returncode


if __name__ == "__main__":
    sys.exit(main())
