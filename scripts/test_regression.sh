#!/usr/bin/env bash
# Runs tests/regression/*.upp and compares stdout and exit code.
set -u
cd "$(dirname "$0")/.."
C="${ULANG_COMPILER:-compiler/build/ulang++}"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
fail=0
for src in tests/regression/*.upp; do
  base="${src%.upp}"; bin="$tmp/$(basename "$base")"
  if ! "$C" build --target linux -o "$bin" "$src" >"$tmp/log" 2>&1; then
    echo "FAIL (build) $src"; cat "$tmp/log"; fail=1; continue
  fi
  out="$(timeout 20 "$bin")"; rc=$?
  if [[ "$rc" != "$(cat "$base.rc")" || "$out" != "$(cat "$base.out")" ]]; then
    echo "FAIL $src (rc=$rc)"; fail=1
  else
    echo "ok   $src"
  fi
done
exit $fail
