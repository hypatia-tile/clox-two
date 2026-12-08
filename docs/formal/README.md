# Formal package (Lean 4)

Lean 4 model of clox-two. Roadmap: [PLAN.md](PLAN.md).

## Status

| Phase | Focus | State |
|-------|--------|-------|
| 0 | Lake + Nix scaffold, module tree | done |
| 1 | S0 expr eval + stack VM + `compile_correct` | done |
| 2 | S1–S2 statements + environments | next |

**Eval style:** big-step through subset gates S0–S3 (`Clox.Eval`).

Phase 1 theorem (no `sorry`):

```lean
theorem compile_correct (e : Expr) (s : List Value) :
    run (compile e) s = (eval e).map (fun v => v :: s)
```

See `formal/Clox/Proofs/ExprCompile.lean`. Arithmetic smoke oracle lives in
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
    Value.lean
    Eval.lean            # big-step eval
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
