#!/usr/bin/env python3
"""Verify user game files before building/playing. No game data is read
beyond headers (package) or hashed (xex) - same pinning as the launcher.

Usage: verify_input.py <LIVE_PACKAGE | extracted_folder>
Exit 0 = supported Castle Crashers (584108B7) input, 2 = wrong input.
"""
import hashlib
import struct
import sys
from pathlib import Path

TITLE_ID = "584108B7"
EXPECTED_PACKAGE_SHA256 = "ed7b65a8de5a70fabd311df4e542cf21adad9a75ac568b5f0a8c404c31d41e74"
EXPECTED_XEX_SHA256 = "825e9c8cb951d62ce954901488c5b783349c98cc5c03bd08ea0739df3af5d9ad"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    path = Path(sys.argv[1])
    if path.is_dir():
        xex = path / "default.xex"
        if not xex.exists():
            print(f"wrong-input: folder has no default.xex: {path}")
            return 2
        digest = sha256(xex)
        print(f"folder OK: {xex} sha256={digest}")
        if digest != EXPECTED_XEX_SHA256:
            print(f"warning: pinned XEX hash is {EXPECTED_XEX_SHA256}")
        return 0
    if not path.is_file():
        print(f"wrong-input: not a file or folder: {path}")
        return 2
    with path.open("rb") as f:
        header = f.read(0x400)
    magic = header[:4].decode("ascii", "replace")
    if magic not in ("LIVE", "PIRS", "CON "):
        print(f"wrong-input: not an STFS/LIVE package (magic {magic!r})")
        return 2
    title_id = f"{struct.unpack('>I', header[0x360:0x364])[0]:08X}"
    media_id = f"{struct.unpack('>I', header[0x354:0x358])[0]:08X}"
    if title_id != TITLE_ID:
        print(f"wrong-input: title id {title_id} != {TITLE_ID}")
        return 2
    digest = sha256(path)
    print(f"package OK: title {title_id} media {media_id} sha256={digest}")
    if digest != EXPECTED_PACKAGE_SHA256:
        print(f"warning: pinned package hash is {EXPECTED_PACKAGE_SHA256}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
