# Formal package (Lean 4)

Lean 4 model of clox-two. Roadmap: [PLAN.md](PLAN.md).

## Status

| Phase | Focus | State |
|-------|--------|-------|
| 0 | Lake + Nix scaffold, module tree | done |
| 1 | S0 `Eval` Prop + stack VM + `compile_correct` | done |
| 2 | S1–S2 statements + state-threading `Exec` | done |
| 3 | S2 resolve (`Binding` / errors / erasure) | done |
| 4 | Emit + VM preservation | next |

**Semantics style:** big-step **Prop** carrying `State`:

- `Eval σ e v σ'` — expressions (assignment threads state)
- `Exec σ s σ' t` / `Execs` — statements with print `Trace`
- `resolveProgram` — S2 binding annotations (`local` / `global`)

`evalIn` is proved equivalent to `Eval`. Expression erasure:
`eraseExpr (resolveExpr …) = id` on success. Statement `Exec ↔ execIn` and
full-program resolve erasure remain deferred.

**Proof style:** avoid `native_decide`. Prefer `simp` / `rfl` (definitional
reduction). Resolve uses an explicit `Nat` fuel so concrete programs reduce
in the kernel.

## Build

From the repo root (Lean via the flake):

```bash
nix develop -c bash -lc 'cd formal && lake build'
```

Pinned toolchain: `formal/lean-toolchain` → Lean **v4.10.0**.

## Layout

```
formal/
  Clox/
    Syntax.lean / Value.lean / State.lean
    Eval.lean / Exec.lean
    Resolve.lean         # Binding + resolveProgram
    Chunk.lean / VM.lean / Emit.lean
    Proofs/ExprCompile.lean
    Proofs/Resolve.lean  # eraseExpr theorem
    Conformance.lean     # arith / vars / resolve fixtures
```

## CI sketch

```bash
nix develop -c bash -lc 'cd formal && lake build'
meson test -C build
```
