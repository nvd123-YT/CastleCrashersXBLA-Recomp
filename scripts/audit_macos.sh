#!/usr/bin/env bash
# Inspect every Mach-O executable/library in the bundle and reject unresolved
# non-system install names, including absolute paths from the build machine.
set -euo pipefail
DIR="${1:?bundle dir}"
fail=0
command -v otool >/dev/null || { echo "AUDIT FAIL: otool is required"; exit 1; }
while IFS= read -r -d '' bin; do
  file -b "$bin" | grep -q 'Mach-O' || continue
  echo "Checking Mach-O dependencies: ${bin#"$DIR"/}"
  while IFS= read -r dep; do
    # otool -L lists a dylib's own install ID as its first entry; it is not
    # a load dependency. Other binaries referencing that absolute ID still fail.
    [ "$dep" = "$bin" ] && continue
    case "$dep" in
      /usr/lib/*|/System/Library/*) continue ;;
      @rpath/*|@loader_path/*|@executable_path/*)
        name=${dep##*/}
        if ! find "$DIR" -type f -name "$name" -print -quit | grep -q .; then
          echo "AUDIT FAIL: $bin needs $dep (not bundled)"; fail=1
        fi ;;
      /*)
        echo "AUDIT FAIL: $bin contains non-system absolute dependency $dep"; fail=1 ;;
      *)
        echo "AUDIT FAIL: $bin contains unsupported install name $dep"; fail=1 ;;
    esac
  done < <(otool -L "$bin" | tail -n +2 | awk '{print $1}')
done < <(find "$DIR" -type f -print0)
[ "$fail" -eq 0 ] || exit 1
echo "audit_macos: OK ($DIR)"