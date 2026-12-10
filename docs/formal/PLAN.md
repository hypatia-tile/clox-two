# Formalization plan (Lean 4)

Living roadmap for the Lean 4 formalization of clox-two.
Goal: use Lean to specify **evaluation** and **compilation** semantics aligned with
clox-two’s passes, prove preservation between stages, and use that model as a
**specification / oracle** that helps validate the C implementation.

**Status:** Phase 0–4 done (S2 gated) · next = Phase 5 (functions) or S3 control in emit. Design may still be revised.

Related C pipeline: [ARCHITECTURE.md](../ARCHITECTURE.md), [DESIGN.md](../DESIGN.md).

## 1. What we are (and are not) verifying

### In scope

| Artifact | Role |
|----------|------|
| Lean AST | Mirror of `src/ast.h` (idealized; no `Token*` / allocator noise) |
| Eval semantics | Reference meaning of programs (big-step and/or small-step) |
| Resolve semantics | Pass “annotate bindings” as a pure function on ASTs |
| Emit semantics | Resolved AST → bytecode (`Chunk` model) |
| VM semantics | Small-step (or fueled big-step) on bytecode |
| Preservation theorems | e.g. `vm(emit(resolve(p))) ≈ eval(p)` on a defined subset |
| Conformance bridge | Shared fixtures: Lean oracle vs C smoke / differential tests |

### Out of scope (until much later, if ever)

- Machine-checked proof that the **C source** implements the Lean model
  (that needs a C semantics / VST-style stack; different project scale).
- GC correctness, NaN boxing, OS I/O, `clock` native beyond a stub.
- Full Lox on day one (classes, closures, `super` come in late phases).
- Replacing Meson tests — Lean **supplements** them.

**Working stance:** Lean owns the *spec*. C owns the *product*. We prove facts
about the spec and continuously check that C agrees on fixtures.

Useful background (not assumed):

- [Operational semantics](https://en.wikipedia.org/wiki/Operational_semantics)
- [Compiler correctness](https://en.wikipedia.org/wiki/Compiler_correctness)
- Lean 4 ports of Leroy-style tutorials, e.g.
  [focs-lab/compiler-verification-tutorial](https://github.com/focs-lab/compiler-verification-tutorial)

## 2. Semantic layers ↔ clox-two passes

Keep Lean stages isomorphic to the C pipeline so theorems map to files.

```
 source text          (C: scanner — optional in Lean; may start from AST)
      │
      ▼
 ┌─────────┐
 │  AST    │   Lean: Syntax.lean   ↔  src/ast.h, parser output
 └────┬────┘
      │  eval ──────────────────────────────►  “source truth”
      │                                         (Eval.lean)
      ▼
 ┌─────────┐
 │ resolve │   Lean: Resolve.lean  ↔  src/resolve.c
 └────┬────┘     theorem: resolve preserves eval (on success)
      ▼
 ┌─────────┐
 │  emit   │   Lean: Emit.lean     ↔  src/compiler.c
 └────┬────┘
      ▼
 ┌─────────┐
 │   VM    │   Lean: VM.lean       ↔  src/vm.c (idealized, no GC)
 └─────────┘     theorem: emit+VM = eval ∘ resolve⁻¹ / eval
```

Pass-level obligations (target shape; exact statements evolve):

1. **Parse (optional early):** if we model a parser, `parse` is trusted or
   tested, not necessarily proved correct against an English grammar.
2. **Eval / Exec:** inductive Prop `Eval σ e v σ'` and `Exec σ s σ' t` with
   explicit `State`. Executable `evalIn` / `execIn` are oracles (`evalIn` ↔
   `Eval` proved; `Exec` ↔ `execIn` deferred).
3. **Resolve:** `resolve : Ast → Except Error ResolvedAst`  
   - *Soundness:* successful resolve does not change meaning under eval.  
   - *Progress/diagnostics:* ill-scoped programs fail resolve (selected rules).
4. **Emit + VM:** `compile = emit ∘ resolve`  
   - *Preservation:* if `resolve p = ok rp` and `eval p = ok v/trace`, then
     `run (emit rp) = ok v/trace` (same observations).

“Observations” for Lox: primarily the **print trace** (list of values), plus
termination vs runtime error. Pure expressions can use returned values.

## 3. Language subsets (gates)

Each phase freezes a **Lox subset**. C smoke tests and Lean examples share the
same subset. Do not advance the subset until the phase’s theorems (or agreed
`sorry`-budget) and conformance checks are green.

| Gate | Features |
|------|----------|
| **S0** | Literals, arithmetic/comparison, unary `!`/`-`, grouping |
| **S1** | `print`, expression stmts, globals `var` / assign |
| **S2** | Blocks, locals, shadowing, resolve slots |
| **S3** | `if` / `while` / desugared `for`, logical `and`/`or` |
| **S4** | Functions, calls, `return` (no closures yet) |
| **S5** | Closures + upvalues |
| **S6** | Classes, methods, `this` |
| **S7** | Inheritance, `super` |

Mapping to C: existing `tests/smoke/*` already span S0–S7; formal work starts
at S0–S2 and grows.

## 4. Phased roadmap

### Phase 0 — Scaffolding (tooling only) — **done**

**Deliverables**

- `formal/` Lake package (Lean 4), wired into Nix flake (`lean4` / `elan`).
- `docs/formal/README.md`: how to `lake build`, CI sketch.
- Empty module tree: `Clox.Syntax`, `Clox.Eval`, … with module docs.
- Decision recorded: **big-step for eval (S0–S3)**; introduce small-step when
  loops/divergence proofs need it (standard Leroy pattern).

**Exit criteria:** `lake build` in `nix develop`; no proofs required.

**Effort shape:** small (repo + flake); no C changes required.

---

### Phase 1 — S0 expressions: eval + stack machine + `compile_correct` — **done**

Classic “expression compiler” slice (see Lean compiler capstone tutorials).

**Deliverables**

- Inductive `Expr` (subset of AST) and `State` (env; extensible).
- Primary semantics: inductive Prop `Eval σ e v σ'` (state in and out).
- Oracle: `evalIn σ e : Option (Value × State)`, with `Eval ↔ evalIn = some`.
- Stack `Instr` + `run`.
- `compile : Expr → Option (List Instr)` (S0 only; vars/assign → `none`).
- Theorems in `Clox.Proofs.ExprCompile` (no `sorry`):
  - `compile e = some code → run code s = (evalIn σ e).map (fun p => p.1 :: s)`
  - `Eval σ e v σ' → run code s = some (v :: s)` (when compile succeeds)
- Conformance: Lean `#eval` / `simp`/`rfl` fixtures aligned with
  `tests/smoke/arith.lox` (`3`, `11`, `9`).

**Helps C how:** oracle for arithmetic/expr bytecode; can differentially test
`OP_CONSTANT` / binary ops via extracted expectations or shared fixtures.

**Exit criteria:** theorem with no `sorry`; a few `#eval` examples matching
smoke `arith.lox` results.

---

### Phase 2 — S1–S2 statements + environments — **done**

**Deliverables**

- `Stmt` (`print` / `var` / `expr` / `block`) + scoped `State` frames.
- Strings + string `+` in `Value` / `evalBinOp`.
- Variables and assignment in `Expr`; `Eval σ e v σ'` threads assigns.
- Big-step Prop `Exec` / `Execs` and `execIn` / `runProgram` oracle.
- Conformance: `vars.lox` → `["hi", "hi!"]` via `simp`/`rfl`.

**Helps C how:** reference for `print` traces and global/local variable
semantics before bytecode enters.

**Exit criteria:** Lean can execute S2 programs to a trace; traces documented
alongside `tests/smoke/vars.lox`.

**Deferred:** `Exec ↔ execIn` equivalence proofs (mutual induction); resolve
slots (Phase 3).

---

### Phase 3 — Resolve pass (S2 focus) — **done**

**Deliverables**

- `Binding` (`local slot` / `global`; upvalues deferred to Phase 6).
- `ResolvedExpr` / `ResolvedStmt` + `resolveProgram` oracle (`src/resolve.c` S2).
- Errors: self-init, duplicate local.
- Theorem: `eraseExpr ∘ resolveExpr = id` on success
  (`Clox.Proofs.Resolve`; full program erasure deferred).
- Fixtures: local slot 1, global, `prog_vars` bindings; failure cases.
- C mirror: `tests/unit/test_resolve.c` covers self-init + duplicate.

**Helps C how:** pin down `src/resolve.c` obligations; bugs like wrong slot
indices become theorem/fixture failures.

**Exit criteria:** resolve soundness for S2; error cases covered by Lean tests
*and* mirrored in `tests/unit/test_resolve.c` / smoke where applicable.

**Deferred:** upvalues; `erase ∘ resolve = id` on whole programs; eval-on-resolved
vs name lookup equivalence beyond erasure.

---

### Phase 4 — Emit + VM for S2–S3 (bytecode preservation) — **done (S2)**

**Deliverables**

- Idealized `Chunk` opcodes: expr ops + `get/setLocal`, `get/set/defineGlobal`,
  `print`, `pop`.
- `emitProgram` on `ResolvedStmt`; `compileProgram = resolve; emit`.
- VM `Config` (stack / slots / globals / trace) + `runCode`.
- Fixture preservation (`simp`/`rfl`, no `native_decide`):
  - `vars.lox`: `runProgram = runCode progVarsCode`
  - `{ var a = 1; print a; }` → `[1]` through compile pipeline

**Helps C how:** the core “compiler correctness” claim for the two-pass
design on the S2 gate; guides `compiler.c` / `vm.c` refactors.

**Exit criteria:** preservation for the gated subset; divergence/`while`
handled via fuel or separate “terminating programs” hypothesis initially.

**Deferred:** S3 control-flow opcodes (`jump` / `loop`); a general
∀-program preservation theorem beyond fixtures.

---

### Phase 5 — S4 functions (no closures)

**Deliverables**

- Function values, call frames in both eval and VM models.
- Extend resolve/emit/preservation.

**Exit criteria:** `functions.lox`-like traces match; call arity errors modeled.

---

### Phase 6 — S5 closures / upvalues

**Deliverables**

- Explicit upvalue graphs in Lean (easier than C pointers).
- Resolve upvalue indices + VM `OP_CLOSURE` / `OP_GET_UPVALUE` model.
- Preservation under a clear ownership story (no GC: values are pure/persistent
  in the math model).

**Exit criteria:** closure smoke parity; document intentional GC abstraction
gap in FAQ.

---

### Phase 7 — S6–S7 classes

**Deliverables**

- Objects as finite maps; method lookup; `this` / `super` binding rules
  matching resolve+VM.
- Preservation on a trimmed class subset first (`classes.lox` core).

**Exit criteria:** method / inheritance traces match C; remaining Lox corners
listed as known gaps.

---

### Phase 8 — Conformance bridge (ongoing from Phase 2)

Not a single bang; thicken over time:

1. **Shared fixtures:** JSON or line-oriented “program → expected trace”
   generated from Lean (`lake exe` / `#eval`) and checked by C harness.
2. **Subset tags:** each fixture declares `S2`, `S4`, … so C and Lean filter.
3. **Optional:** serialize C disassembly / constant pools for Lean to typecheck
   against emit (heavier; defer until Phase 4 is stable).

**Exit criteria:** CI job runs `lake build` + fixture export + C differential
on the gated subset.

## 5. Suggested repository layout

```
formal/                         # Lake package root
  lakefile.lean
  lean-toolchain
  Clox/
    Syntax.lean                 # AST
    Value.lean
    Eval.lean                   # evaluation semantics
    Resolve.lean                # pass 2a
    Chunk.lean / VM.lean        # bytecode + machine
    Emit.lean                   # pass 2b
    Compile.lean                # resolve ≫ emit
    Proofs/
      ExprCompile.lean          # Phase 1
      ResolveSound.lean         # Phase 3
      Preserve.lean             # Phase 4+
    Conformance/
      Fixtures.lean
docs/formal/
  PLAN.md                       # this file
  README.md                     # Phase 0
flake.nix                       # + lean4 / elan for formal shell or overlay
```

C tree stays authoritative for the shipping VM; `formal/` must not import C.

## 6. Proof methodology (defaults)

| Topic | Default choice | Why |
|-------|----------------|-----|
| Eval (early) | Big-step | Matches “script runs to trace”; easy induction for compile proofs |
| Eval (loops/divergence) | Add small-step + simulation later | Leroy-style terminating + diverging theorems |
| VM | Small-step / fueled `run` | Matches `vm.c` loop; fuel avoids nontermination in Lean |
| Values | Pure inductive (`nil`, `bool`, `num`, `string`, later closures) | No GC in the math model |
| Errors | `Except` / sum types | Mirror compile vs runtime split |
| `sorry` policy | Allowed only at phase boundaries, listed in PR; removed before gate closes | Keeps momentum without fake certainty |

## 7. How this helps the C implementation (concrete)

1. **Spec ambiguity → Lean definition.** Disputes about Lox edge cases become
   “what does `Eval` say?” then adjust C or Lean deliberately.
2. **Resolve/emit refactors.** Preservation theorems break when slot numbering
   or jump patching drifts — earlier than subtle smoke failures.
3. **Oracle fixtures.** Lean-produced traces become expected outputs for new
   smoke tests (especially error paths hard to assert in C alone).
4. **Benchmark-safe refactors.** Semantic gates (formal + smoke) separate
   “same meaning” from “faster” (see [TESTING.md](../TESTING.md)).

## 8. Risks and mitigations

| Risk | Mitigation |
|------|------------|
| Scope explosion (full Lox) | Hard subset gates S0…S7; prove before growing |
| Closures / mutation / GC | Pure values in Lean; document abstraction gap |
| Divergence | Fuel or terminating-program hypotheses until Phase 4+ |
| Tooling drift (Lean versions) | Pin `lean-toolchain`; Nix flake input |
| Dual maintenance (C AST ↔ Lean AST) | Keep Lean AST close to `ast.h`; conformance fixtures |
| False confidence | Never claim “C verified”; claim “model proved + C matches fixtures” |

## 9. Proposed first implementation slice (after plan approval)

Phases 0–4 (S2) are **done**. Next slice options:

1. **Phase 5:** functions (no closures) — preferred roadmap order, or
2. Extend Phase 4 with S3 `if`/`while` jumps before functions.

Do **not** mix both in one PR.

## 10. Open decisions

Resolved at Phase 0–4 (see also `docs/formal/README.md`):

1. **Lean version pin:** nixpkgs (`nixos-24.11`) `lean4` **v4.10.0**, mirrored
   in `formal/lean-toolchain`. Prefer flake `PATH` over a separate Elan install.
2. **Monorepo vs submodule:** monorepo `formal/`.
3. **Big-step-only until S3?** **Yes**. Form: inductive **Prop with `State`**
   (`Eval σ e v σ'`, `Exec σ s σ' t`); oracles are derived / companion, not the
   sole definition of meaning. Shape may still be revised.
4. **Print trace representation:** `Trace := List Value`, render with
   `Value.toPrintString` for smoke.
5. **Parser in Lean?** **No** until at least Phase 4; hand-build ASTs in Lean;
   C parser stays separately tested.
6. **`native_decide`?** **Avoid.** Use `simp` / `rfl` (and fuelled oracles
   when needed so concrete goals reduce in the kernel).

## 11. Phase log

| Phase | Status | Notes |
|-------|--------|-------|
| 0 | Done | Lake + flake Lean; module tree |
| 1 | Done | S0 `Eval` Prop + `compile_correct`; arith.lox |
| 2 | Done | S1–S2 `Exec` + scoped state; vars.lox |
| 3 | Done | S2 resolve + erasure (expr); test_resolve |
| 4 | Done (S2) | emit+VM; vars.lox preservation fixtures |
| 5+ | Not started | functions next (or S3 jumps) |
