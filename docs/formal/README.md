# Formal package (Lean 4)

Lean 4 model of clox-two. Roadmap: [PLAN.md](PLAN.md).

## Status

| Phase | Focus | State |
|-------|--------|-------|
| 0 | Lake + Nix scaffold, module tree | done |
| 1 | S0 `Eval σ e v` Prop + stack VM + `compile_correct` | done |
| 2 | S1–S2 statements + state-threading `Exec` | next |

**Eval style:** big-step **Prop** carrying `State` (`Eval σ e v`), through S0–S3.
`evalIn` / `eval` are executable oracles proved equivalent to the judgment.

Phase 1 theorems (no `sorry`):

```lean
inductive Eval : State → Expr → Value → Prop
theorem compile_preserves_eval {σ e v} (h : Eval σ e v) (s) :
    run (compile e) s = some (v :: s)
```

See `formal/Clox/Eval.lean`, `formal/Clox/State.lean`,
`formal/Clox/Proofs/ExprCompile.lean`. Arithmetic smoke oracle:
`formal/Clox/Conformance.lean` (matches `tests/smoke/arith.expected`).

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
    Syntax.lean          # S0 Expr AST + smoke examples
    Value.lean / State.lean
    Eval.lean            # Eval σ e v (Prop) + evalIn oracle
    Resolve.lean         # pass 2a (stub until Phase 3)
    Chunk.lean / VM.lean # Instr + stack run
    Emit.lean / Compile.lean
    Proofs.lean          # → Proofs/ExprCompile.lean
    Conformance.lean     # arith.lox oracle bridge
```

## CI sketch

Not wired yet. Intended check:

```bash
nix develop -c bash -lc 'cd formal && lake build'
```

Keep this separate from `meson test` so C and Lean failures stay obvious.
