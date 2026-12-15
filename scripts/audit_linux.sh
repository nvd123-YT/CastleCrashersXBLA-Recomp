#!/usr/bin/env bash
# Audit the complete ELF dependency closure, not only the main game executable.
set -euo pipefail
DIR="${1:?bundle dir}"
fail=0
command -v readelf >/dev/null || { echo "AUDIT FAIL: readelf is required"; exit 1; }
command -v ldd >/dev/null || { echo "AUDIT FAIL: ldd is required"; exit 1; }
shopt -s nullglob
files=("$DIR/castle_crashers" "$DIR/rexglue" "$DIR"/*.so "$DIR"/*.so.*)
for f in "${files[@]}"; do
  [ -f "$f" ] || continue
  readelf -h "$f" >/dev/null 2>&1 || continue
  echo "Checking ELF dependencies: $(basename "$f")"
  out=$(ldd "$f" 2>&1) || { echo "AUDIT FAIL: ldd failed for $f"; echo "$out"; fail=1; continue; }
  if grep -q "not found" <<<"$out"; then
    echo "AUDIT FAIL: unresolved dependency in $f"
    grep "not found" <<<"$out"
    fail=1
  fi
done
{
  echo "glibc ceilings:"
  for f in "${files[@]}"; do
    [ -f "$f" ] || continue
    readelf -h "$f" >/dev/null 2>&1 || continue
    v=$(readelf --version-info "$f" 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1 || true)
    [ -n "$v" ] && echo "  $(basename "$f"): $v"
  done
} | tee -a "$DIR/BUILD-INFO.txt"
[ "$fail" -eq 0 ] || exit 1
echo "audit_linux: OK ($DIR)"