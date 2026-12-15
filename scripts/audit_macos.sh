#!/usr/bin/env bash
# macOS bundle audit: every @rpath/@executable_path dependency of the exe
# and bundled dylibs must resolve inside the bundle (or be a system lib).
# Fails loudly on absolute /Users/... paths - the classic packaging bug.
set -euo pipefail
DIR="${1:?bundle dir}"
fail=0
check() {
  local bin="$1"
  while IFS= read -r dep; do
    case "$dep" in
      @rpath/*|@executable_path/*|@loader_path/*)
        local name="${dep##*/}"
        if [ ! -e "$DIR/$name" ] && [ ! -e "$DIR/lib/$name" ] && [ ! -e "$(dirname "$bin")/$name" ]; then
          echo "AUDIT FAIL: $bin needs $dep (not in bundle)"; fail=1
        fi ;;
      /Users/*) echo "AUDIT FAIL: $bin has absolute build-machine path $dep"; fail=1 ;;
      /usr/lib/*|/System/*) ;;
      *) echo "AUDIT WARN: $bin -> $dep" ;;
    esac
  done < <(otool -L "$bin" | tail -n +2 | awk '{print $1}')
}
check "$DIR/castle_crashers"
[ -e "$DIR/rexglue" ] && check "$DIR/rexglue"
for d in "$DIR"/*.dylib; do [ -e "$d" ] && check "$d"; done
[ "$fail" = 0 ] && echo "audit_macos: OK ($DIR)"
exit "$fail"
