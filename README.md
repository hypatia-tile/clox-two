# clox-two

A **two-pass** bytecode VM for the [Lox](https://craftinginterpreters.com/the-lox-language.html)
language from *Crafting Interpreters*.

Unlike the book’s single-pass clox compiler (parse and emit interleaved), this
project builds an AST first, resolves names, then emits bytecode. See
[docs/DESIGN.md](docs/DESIGN.md), [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md),
and [docs/FAQ.md](docs/FAQ.md). Contributor / agent conventions live in
[AGENTS.md](AGENTS.md).

## Requirements

- [Nix](https://nix.dev/) with flakes enabled, **or** Clang 18+ and Meson 1.3+
- C23 (`-std=c23`)

## Build

```bash
nix develop -c meson setup build
nix develop -c meson compile -C build
nix develop -c meson test -C build
```

With [direnv](https://direnv.net/) and [nix-direnv](https://github.com/nix-community/nix-direnv),
run `direnv allow` once; the checked-in `.envrc` (`use flake`) then loads the dev shell
on `cd`, so the `nix develop -c` prefix can be dropped.

Without Nix (Clang must accept `-std=c23`):

```bash
CC=clang meson setup build
meson compile -C build
meson test -C build
```

## Run

```bash
./build/clox                  # REPL
./build/clox path/to/file.lox
```

Exit codes follow the book: `65` compile error, `70` runtime error, `74` I/O.

## Layout

| Path | Purpose |
|------|---------|
| `src/` | Interpreter sources (headers next to `.c` files) |
| `tests/unit/` | Small C harnesses linked to `libclox` |
| `tests/smoke/` | End-to-end `.lox` scripts vs `.expected` output |
| `tests/cli/` | `clox` process exit codes |
| `bench/` | Workloads + in-process `bench_runner` (`meson benchmark`) |
| `docs/` | Design notes, FAQ, testing guide, and test plan (English) |
| `AGENTS.md` | Contributor / agent conventions |

## Pipeline

```mermaid
flowchart LR
  source["source"] --> scanner["scanner"]
  scanner --> parser["parser AST"]
  parser --> resolve["resolve"]
  resolve --> emit["emit"]
  emit --> vm["VM"]
```

Pass 1 is scanner through parser. Pass 2 is resolve through emit.
Parse and allocation diagrams are in
[ARCHITECTURE.md](docs/ARCHITECTURE.md#parse-to-ast).

## Benchmarks

```bash
meson test -C build --benchmark
# or: ./build/bench_runner --repeat 5 bench/fib.lox
```

Details: [docs/TESTING.md](docs/TESTING.md). What the suite checks:
[docs/TEST_PLAN.md](docs/TEST_PLAN.md).

CI (`.github/workflows/ci.yml`) builds with the Nix flake and runs
`meson test` on `main` and pull requests when code, tests, or the
workflow change. Markdown-only and `docs/`-only updates skip CI.
Benchmarks are not a CI gate.

## References

- [Crafting Interpreters — A Bytecode Virtual Machine](https://craftinginterpreters.com/a-bytecode-virtual-machine.html)
- [Meson documentation](https://mesonbuild.com/)
- [Nix flakes](https://nix.dev/concepts/flakes.html)
- [C23 on cppreference](https://en.cppreference.com/w/c/23)
