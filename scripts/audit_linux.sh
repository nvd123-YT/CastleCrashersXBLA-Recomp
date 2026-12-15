#!/usr/bin/env bash
# Linux bundle audit: ldd must be clean; record glibc ceilings per file.
set -euo pipefail
DIR="${1:?bundle dir}"
fail=0
out="$(cd "$DIR" && ldd ./castle_crashers 2>&1 || true)"
echo "$out" | grep -q "not found" && { echo "AUDIT FAIL: ldd reports missing libs:"; echo "$out" | grep "not found"; fail=1; }
{
  echo "glibc ceilings:"
  for f in "$DIR/castle_crashers" "$DIR"/*.so*; do
    [ -f "$f" ] || continue
    v="$(readelf --version-info "$f" 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1 || true)"
    [ -n "$v" ] && echo "  $(basename "$f"): $v"
  done
} | tee -a "$DIR/BUILD-INFO.txt"
[ "$fail" = 0 ] && echo "audit_linux: OK ($DIR)"
exit "$fail"
