# Agent notes for clox-two

Conventions for humans and coding agents working in this repository.

## Tooling

- **Environment:** Nix flake (`nix develop`) with `clangStdenv` so `-std=c23` works.
- **Build:** Meson + Ninja. Prefer `PYTHONNOUSERSITE=1` inside the flake so a pip Meson cannot shadow Nix’s.
- **Language:** C23. Keep the first versions plain and readable; avoid clever macros beyond the small `ALLOCATE` / `GROW_ARRAY` family.

```bash
nix develop -c sh -c 'meson setup build && meson compile -C build && meson test -C build'
nix develop -c bash -lc 'cd formal && lake build'   # Lean model (Phase 0+)
```

Without Nix: `CC=clang meson setup build && meson compile -C build && meson test -C build`.
Lean: use the flake shell (pinned v4.10.0) or a matching Elan toolchain — see
`docs/formal/README.md`.

## Architecture (do not regress)

Two-pass pipeline — see `docs/DESIGN.md` and `docs/ARCHITECTURE.md`:

1. Scanner → Parser → **AST**
2. Resolve → Emit bytecode → **VM**

Do not collapse back into a single-pass parse-and-emit compiler without an explicit design decision recorded in `docs/DESIGN.md`.

## Git & commits

- Branch from `main` as `cursor/<descriptive-name>-…` when using Cloud Agents; otherwise use a clear feature branch name.
- **Conventional Commits** ([spec](https://www.conventionalcommits.org/)):

  | Type | Use for |
  |------|---------|
  | `feat` | User-visible capability (scanner, VM opcode, language feature) |
  | `fix` | Bug fix |
  | `test` | Tests only |
  | `docs` | Documentation / FAQ / AGENTS |
  | `chore` | Build, flake, license, merge commits |
  | `refactor` | Behavior-preserving structure changes |

- Prefer **stacked commits** that each leave the tree buildable when practical (scaffold → runtime → scanner → parser → resolve/emit → VM → tests).
- Commit messages: imperative mood, subject ≤ ~72 chars, blank line, short body explaining *why* when non-obvious.
- Do not put secrets in the repo. Do not force-push `main`.

## Documentation

- All project docs are **English** (`README.md`, `docs/*`, `AGENTS.md`).
- Readers know C basics (pointers, `malloc`). For everything else, prefer a short note plus a link over a long tutorial.
- Design decisions go in `docs/DESIGN.md`; Q&A in `docs/FAQ.md`.

## Code style

- Pass **`Scanner*`** / **`VM*`** explicitly; do not reintroduce program-lifetime globals for them (see FAQ).
- AST memory is **not** GC-managed; the runtime heap goes through `reallocate(VM*, …)`.
- `werror` is on; fix warnings instead of disabling them casually.
- Tests: unit harnesses under `tests/unit/`, Lox smoke scripts under `tests/smoke/`.
  See [docs/TESTING.md](docs/TESTING.md). Benchmarks live under `bench/` and run via
  `meson test --benchmark` (they are **not** gated by plain `meson test`).

## PR checklist

- [ ] `meson test` passes (unit + smoke)
- [ ] New behavior / bugfixes include a regression test when practical
- [ ] Docs updated if behavior or conventions changed
- [ ] Conventional commits on the branch
- [ ] For performance-oriented refactors: note before/after `meson test --benchmark` medians
