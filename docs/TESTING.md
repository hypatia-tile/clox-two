# Testing and benchmarks

What to check is in [TEST_PLAN.md](TEST_PLAN.md). This file describes
how the suite runs and which harness a new check uses.

## Unit tests

Small C programs under `tests/unit/` link against `libclox`. Shared helpers
live in `tests/harness.h`.

```bash
meson test -C build --suite unit
```

Prefer unit tests for:

- Pure modules (scanner, table, chunk)
- Compile / runtime **error** paths (exit status, not stdout)
- Language features that are awkward to assert via printed text alone

## Smoke tests

Lox scripts under `tests/smoke/`. Each `foo.lox` has a `foo.expected` stdout
file. The runner fails on non-zero exit or `diff` mismatch.

```bash
meson test -C build --suite smoke
```

Add a smoke case when a feature’s **happy-path output** should stay stable
across refactors.

## CLI tests

`tests/cli/run_cli.sh` runs `clox` and checks the process exit codes for a
successful file, a compile error, a runtime error, a missing file, and bad
usage.

```bash
meson test -C build --suite cli
```

## Benchmarks

**Policy:** keep the custom harness for now (see
[FAQ — Criterion vs custom](FAQ.md#criterion-or-google-benchmark-vs-the-custom-bench_runner)).
Do not pull Criterion / Google Benchmark into the C tree unless we start
microbenchmarking VM internals with statistical gates.

| Kind | Path | What it measures |
|------|------|------------------|
| In-process | `bench/bench_runner` | `clock()` around `interpret()` (no process spawn) |
| Process | `bench/run_bench.sh` + `clox` | Wall clock including startup |

Workloads (inspired by the book’s chapter exercises):

- `fib.lox` — recursive arithmetic
- `invocation.lox` — deep call stack / call overhead
- `method_call.lox` — method invoke
- `instantiate.lox` — class allocation
- `properties.lox` — field get/set
- `trees.lox` — allocation + GC pressure

```bash
meson compile -C build

# In-process suite (Meson 1.x)
meson test -C build --benchmark

# Or manually:
./build/bench_runner --repeat 5 bench/fib.lox
BENCH_REPEAT=5 ./bench/run_bench.sh ./build/clox ./bench process
BENCH_REPEAT=5 ./bench/run_bench.sh ./build/bench_runner ./bench inproc
```

For a performance-oriented change, put before/after medians in the pull
request description, not in the repo. Do not treat noisy CI times as
pass/fail gates.

Reading the numbers:

- Compare **medians** over several repeats; means are skewed by outliers.
- `invocation` is noisy (several ms run to run); read a swing of a few
  tens of percent as "not slower", not as a speedup.
- Workloads under ~5 ms (`method_call`, `properties`) are dominated by
  process startup in the process runner; use `bench_runner` for them.

## CI

GitHub Actions workflow [`.github/workflows/ci.yml`](../.github/workflows/ci.yml)
runs on pushes to `main` and on pull requests, unless the change is only
Markdown or files under `docs/`:

1. Enter the flake dev shell (`nix develop`).
2. `meson setup` / `meson compile` / `meson test` (unit, smoke, and CLI).
3. `nix build .#default` for the release package.

Benchmarks are **not** part of CI. They stay local / manual (`meson test --benchmark`).

## Conventions while refactoring

1. Keep `meson test` green on every commit when practical.
2. When changing semantics, update smoke `.expected` in the **same** commit.
3. Prefer adding a regression test that would have caught the bug before the fix.
   If the observation is missing from [TEST_PLAN.md](TEST_PLAN.md), add the
   viewpoint there in the same change.
4. Benchmarks are **not** Meson tests (they are `benchmark()`); they do not
   fail the default `meson test` run.
