# Benchmark: before vs after `Scanner*` / `VM*` refactor

| | SHA |
|---|---|
| **before** | `b64d03b` (stage 1 merge / `v0.1.0`) |
| **after** | `f0fde13` (pointerize merge) |

- Build: Meson `debugoptimized`, Clang
- Timing: process wall clock (`time.perf_counter`), stdout discarded
- Repeats: **7** per binary × workload; compare **medians**
- Workloads: `bench/*.lox` from the post-harness tree (same scripts for both binaries)

| Benchmark | before (median s) | after (median s) | Δ s | Δ % |
|---|---:|---:|---:|---:|
| `fib` | 0.0226 | 0.0221 | −0.0005 | **−2.2%** |
| `invocation` | 0.0409 | 0.0306 | −0.0103 | **−25.2%** |
| `method_call` | 0.0043 | 0.0043 | −0.0000 | −0.6% |
| `instantiate` | 0.0058 | 0.0057 | −0.0001 | −1.2% |
| `properties` | 0.0044 | 0.0044 | −0.0001 | −1.7% |
| `trees` | 0.0027 | 0.0024 | −0.0002 | **−9.1%** |

Positive Δ% would mean after is slower. Here every median is flat or slightly faster.

## Notes

- Passing `VM*` / `Scanner*` did **not** show a measurable regression on these workloads under `debugoptimized`.
- `invocation` has higher run-to-run noise (stdev ≈ 5 ms on both sides); treat the −25% figure as “not slower,” not as a claimed speedup.
- Microbenches under ~5 ms (`method_call`, `properties`) are dominated by process startup; prefer `bench_runner` in-process timing for tighter diffs on those.
- Raw numbers: [pointerize-compare.csv](pointerize-compare.csv).

## Reproduce

```bash
# build two worktrees at b64d03b and f0fde13 with the same Meson options, then:
python3 - <<'PY'
# see agent transcript / re-run the wall-clock harness against bench/*.lox
PY
```
