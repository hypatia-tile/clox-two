#!/usr/bin/env bash
# End-to-end wall-clock timing (includes process startup).
# Usage: run_bench.sh <clox|bench_runner> <bench-dir> [--mode process|inproc]
set -euo pipefail

BIN="${1:?binary}"
DIR="${2:?bench directory}"
MODE="${3:-process}"
REPEAT="${BENCH_REPEAT:-3}"

shopt -s nullglob
printf 'benchmark,seconds,mode\n'
for src in "$DIR"/*.lox; do
  name="$(basename "$src")"
  if [[ "$MODE" == "inproc" ]]; then
    # bench_runner prints its own CSV; take the median line.
    out="$("$BIN" --repeat "$REPEAT" "$src")"
    median_line="$(printf '%s\n' "$out" | grep '_median,' | tail -1)"
    seconds="$(printf '%s\n' "$median_line" | cut -d, -f2)"
    printf '%s,%s,inproc\n' "$name" "$seconds"
  else
    # Best of REPEAT wall-clock runs via TIMEFORMAT.
    best=""
    for _ in $(seq 1 "$REPEAT"); do
      TIMEFORMAT='%R'
      # shellcheck disable=SC2034
      t="$( { time "$BIN" "$src" >/dev/null 2>/dev/null; } 2>&1 )"
      if [[ -z "$best" ]] || awk -v a="$t" -v b="$best" 'BEGIN { exit !(a < b) }'; then
        best="$t"
      fi
    done
    printf '%s,%s,process\n' "$name" "$best"
  fi
done
