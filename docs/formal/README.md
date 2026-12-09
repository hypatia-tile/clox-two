# Formal package (Lean 4)

Lean 4 model of clox-two. Roadmap: [PLAN.md](PLAN.md).

## Status

| Phase | Focus | State |
|-------|--------|-------|
| 0 | Lake + Nix scaffold, module tree | done |
| 1 | S0 `Eval` Prop + stack VM + `compile_correct` | done |
| 2 | S1–S2 statements + state-threading `Exec` | done |
| 3 | Resolve pass | next |

**Semantics style:** big-step **Prop** carrying `State`:

- `Eval σ e v σ'` — expressions (assignment threads state)
- `Exec σ s σ' t` / `Execs` — statements with print `Trace`

`evalIn` is proved equivalent to `Eval`. `execIn` / `runProgram` are the
statement oracles used by fixtures (`Exec ↔ execIn` still deferred).

Phase 1 compiler theorem (no `sorry`), when `compile e = some code`:

```lean
run code s = (evalIn σ e).map fun p => p.1 :: s
```

Phase 2 conformance: `runProgram prog_vars` prints `hi` / `hi!`
(see `tests/smoke/vars.expected`).

## Build

From the repo root (Lean via the flake):

```bash
nix develop -c bash -lc 'cd formal && lake build'
```

Or enter the shell once:

```bash
nix develop
cd formal && lake build
```

Pinned toolchain: `formal/lean-toolchain` → Lean **v4.10.0**, matching
`nixpkgs` `nixos-24.11`’s `lean4` package used by the flake. Prefer the
flake’s `lean` / `lake` on `PATH` so Lake does not need a separate Elan
download.

## Layout

```
formal/
  lakefile.toml
  lean-toolchain
  Clox.lean              # library root
  Clox/
    Syntax.lean          # Expr + Stmt + smoke programs
    Value.lean / State.lean
    Eval.lean            # Eval σ e v σ' + evalIn
    Exec.lean            # Exec / Execs + execIn / runProgram
    Resolve.lean         # stub until Phase 3
    Chunk.lean / VM.lean # Instr + stack run (S0)
    Emit.lean / Compile.lean
    Proofs.lean          # → Proofs/ExprCompile.lean
    Conformance.lean     # arith.lox + vars.lox oracles
```

## CI sketch

Not wired yet. Intended check:

```bash
nix develop -c bash -lc 'cd formal && lake build'
```

Keep this separate from `meson test` so C and Lean failures stay obvious.
