#!/usr/bin/env bash
# Compare each *.lox stdout to the matching *.expected file.
set -euo pipefail

CLOX="${1:?clox binary}"
DIR="${2:?smoke directory}"

failed=0
shopt -s nullglob
for src in "$DIR"/*.lox; do
  base="${src%.lox}"
  expected="${base}.expected"
  if [[ ! -f "$expected" ]]; then
    echo "missing expected file: $expected" >&2
    failed=1
    continue
  fi
  actual="$(mktemp)"
  set +e
  "$CLOX" "$src" >"$actual" 2>"${actual}.err"
  status=$?
  set -e
  if [[ $status -ne 0 ]]; then
    echo "FAIL $(basename "$src"): exit $status" >&2
    cat "${actual}.err" >&2 || true
    failed=1
  elif ! diff -u "$expected" "$actual"; then
    echo "FAIL $(basename "$src"): output mismatch" >&2
    failed=1
  else
    echo "ok $(basename "$src")"
  fi
  rm -f "$actual" "${actual}.err"
done

exit "$failed"