# Formal package (Lean 4)

Lean 4 model of clox-two. Roadmap: [PLAN.md](PLAN.md).

## Status

| Phase | Focus | State |
|-------|--------|-------|
| 0 | Lake + Nix scaffold, module tree | done |
| 1 | S0 `Eval` Prop + stack VM + `compile_correct` | done |
| 2 | S1–S2 statements + state-threading `Exec` | done |
| 3 | S2 resolve (`Binding` / errors / erasure) | done |
| 4 | S2 emit + VM preservation fixtures | done |
| 5 | Functions (no closures) | next |

**Semantics style:** big-step **Prop** carrying `State`:

- `Eval σ e v σ'` — expressions (assignment threads state)
- `Exec σ s σ' t` / `Execs` — statements with print `Trace`
- `resolveProgram` — S2 binding annotations (`local` / `global`)
- `compileProgram` — resolve then `emitProgram`; `runCode` for traces

**Proof style:** avoid `native_decide`. Prefer `simp` / `rfl`. Resolve/emit
lists use explicit `Nat` fuel so concrete programs reduce in the kernel.

Phase 4 fixture (no `sorry`):

```lean
theorem prog_vars_preserved :
    runProgram Syntax.prog_vars = runCode progVarsCode
```

## Build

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
    Resolve.lean
    Chunk.lean / VM.lean / Emit.lean / Compile.lean
    Proofs/ExprCompile.lean
    Proofs/Resolve.lean
    Proofs/Preserve.lean   # Phase 4 fixtures
    Conformance.lean
```
