# Agent notes for clox-two

Conventions for humans and coding agents working in this repository.

## Tooling

- **Environment:** Nix flake (`nix develop`) pinned to LLVM 18 (`llvmPackages_18.stdenv`) so `-std=c23` works; see [FAQ](docs/FAQ.md#why-does-the-flake-pin-llvm-18).
- **Build:** Meson + Ninja. Prefer `PYTHONNOUSERSITE=1` inside the flake so a pip Meson cannot shadow Nix’s.
- **Language:** C23. Keep the first versions plain and readable; avoid clever macros beyond the small `ALLOCATE` / `GROW_ARRAY` family.

```bash
nix develop -c sh -c 'meson setup build && meson compile -C build && meson test -C build'
```

Without Nix: `CC=clang meson setup build && meson compile -C build && meson test -C build`.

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
  Docs describe the current state; keep a reason only when it teaches, not as history.
  Update them in the same pull request as the change; see
  [.claude/skills/record-decision/SKILL.md](.claude/skills/record-decision/SKILL.md).
  Claude Code loads that skill from `.claude/skills/`. Cursor loads the
  same directory through `.cursor/skills/record-decision`.

## Code style

- Pass **`Scanner*`** / **`Heap*`** / **`VM*`** explicitly; do not reintroduce program-lifetime globals for them (see FAQ).
- AST memory is **not** GC-managed. `AstProgram` owns a compile-scoped arena; the runtime heap goes through `reallocate(Heap*, …)`.
- `werror` is on; fix warnings instead of disabling them casually.
- **Formatting:** [`.clang-format`](.clang-format) is the rule, with no exceptions
  (no hand alignment, no `// clang-format off`). CI fails on any difference
  (`ninja -C build clang-format-check`); format with `ninja -C build clang-format`.
  Claude Code and Cursor hooks run `scripts/format-changed.sh` after every agent edit.
  To skip the bulk-format commit in `git blame`:
  `git config blame.ignoreRevsFile .git-blame-ignore-revs`.
- Tests: unit harnesses under `tests/unit/`, Lox smoke scripts under `tests/smoke/`.
  How to run them is in [docs/TESTING.md](docs/TESTING.md). What to check
  is in [docs/TEST_PLAN.md](docs/TEST_PLAN.md). Benchmarks live under
  `bench/` and run via `meson test --benchmark` (they are **not** gated
  by plain `meson test`).

## PR checklist

- [ ] `meson test` passes (unit, smoke, and CLI); GitHub Actions CI should be green
- [ ] New behavior / bugfixes include a regression test when practical
- [ ] Docs updated if behavior or conventions changed
- [ ] Conventional commits on the branch
- [ ] For performance-oriented refactors: note before/after `meson test --benchmark` medians
